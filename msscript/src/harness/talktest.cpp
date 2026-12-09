// msscript: a conversation played with no game, for tools/dialog_maker's tests: msharness --talk <commands> <folder>, where
// the folder holds stories.txt, stories/ and scripts/ as a game's msscript folder does. Every command and what comes of it is
// a line that begins with TALK; the maker's own dry run prints the same lines for the same commands.
//   map <map>              the map, for conditions, places and who stands where; the player talks to nobody then
//   use <npc>              the use key at <story>/<npc>; a thing too
//   answer <n>             1 and up
//   stale <n>              the same for the page before this one: nothing may come of it
//   force <n>              a number that was not offered: nothing may come of it
//   key <n>                the same as answer, as the window's key command (talkkeys.cpp), pressed twice
//   far <n> | dead <n>     that key in the same moment as the player is out of reach, or dead: nothing may come of it
//   leave | walk | back    closes the window, walks away (the window closes), comes back
//   die | live             the player's death and the next spawn
//   give <item> <n>, credits <n>, skill <skill> <n>
//   arp job|team|faction <name>, arp <item> <n>      what Apollo RP answers
//   kill <monster> <n>     so many of a kind die by the player's hand
//   reach <place>          stands at <story>/<place>
//   split <item> <n>       a stack of it in two, so many in the new one
//   full | roomy           the inventory takes nothing more, or does again
//   rejoin                 the character is saved, and read again from its file
//   show                   the quests, the items and credits named so far, the objective rows
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Script.h"
#include "Global.h"
#include "Stats/statdefs.h"
#include "Stats/Stats.h"
#include "mshost.h"
#include "../character/character.h"
#include "../character/inventory.h"
#include "../monsters/storybook.h"
#include "../monsters/stores.h"
#undef vector
#include <map>
#include <set>
#include <fstream>
#include <sstream>
#include <stdio.h>

void MSTalkKeys_Press(CBasePlayer *pPlayer, int Serial, int Answer); // talkkeys.cpp

static std::set<std::string> s_Items;
static std::map<std::string, int> s_ArpItems;
static std::set<std::string> s_ArpIs; // "job miner"
static bool s_Full;
static int s_Before;

static std::string Plain(const char *psz)
{
	std::string Out;
	for (; *psz; psz++)
		Out += isalnum((unsigned char)*psz) ? (char)tolower((unsigned char)*psz) : '_';
	return Out;
}
static void Show(CMSMonster *pNPC, CBasePlayer *pPlayer, const mstalkpage_t &Page)
{
	printf("TALK page %s: %s\n", Page.Name.c_str(), Page.Line.c_str());
	if (!Page.Sound.empty())
		printf("TALK   sound %s\n", Page.Sound.c_str());
	mswords_t Log = MSTalk_LogLines(Page, 180);
	for (size_t i = 0; i < Log.size(); i++)
		printf("LOG %s\n", Log[i].c_str());
	for (size_t i = 0; i < Page.Answers.size(); i++)
		printf("TALK   %d%s %s\n", (int)i + 1, Page.Answers[i].Open ? "." : "x", Page.Answers[i].Text.c_str());
}
// A chest of a story: the player empties it at once. What was in it is not in the inventory then; give puts it there
static bool Emptied(msstore_t *pStore, CBasePlayer *pPlayer, CMSMonster *pVendor, int Flags, const char *pszCallback)
{
	pStore->Items.clearitems();
	pStore->Gold = 0;
	return true;
}
static void Closed(CBasePlayer *pPlayer) { printf("TALK closed\n"); }
static void Tell(CBasePlayer *pPlayer, const char *pszText) { printf("TALK told: %s\n", pszText); }
static void QuestNews(CBasePlayer *pPlayer, int Kind, const char *pszText, int Have, int Need)
{
	static const char *const Kinds[] = {"", "new", "step", "done", "failed"};
	printf("TALK quest %s: %s", Kinds[Kind], pszText);
	if (Need)
		printf(" %d/%d", Have, Need);
	printf("\n");
}
static int ArpAnswer(CBasePlayer *pPlayer, const char *pszWhat, const char *pszName, int Count)
{
	std::string What = pszWhat, Name = Plain(pszName);
	if (What == "count")
		return s_ArpItems[Name];
	if (What == "take" || What == "give")
	{
		int Got = What == "take" ? min(Count, s_ArpItems[Name]) : s_Full ? 0 : Count;
		s_ArpItems[Name] += What == "take" ? -Got : Got;
		return Got;
	}
	return s_ArpIs.count(What + " " + Name);
}

static CMSMonster *Find(const std::string &Id)
{
	std::string Script = "stories/" + Id;
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities; i++)
	{
		CBaseEntity *pEnt = (CBaseEntity *)GET_PRIVATE(INDEXENT(i));
		if (pEnt && pEnt->IsMSMonster() && Script == ((CMSMonster *)pEnt)->m_ScriptName.c_str())
			return (CMSMonster *)pEnt;
	}
	return NULL;
}
static void Time(float Seconds)
{
	for (float End = gpGlobals->time + Seconds; gpGlobals->time < End; gpGlobals->time += 0.1f)
	{
		gpGlobals->frametime = 0.1f;
		MSHost_Frame();
		MSTalk_Think();
		MSBook_Think();
	}
}
static void State(CBasePlayer *pPlayer)
{
	static const char *const States[] = {"none", "active", "reward", "done", "failed"};
	for (size_t i = 0; i < g_MSBook.Quests.size(); i++)
	{
		msbookquest_t &Q = g_MSBook.Quests[i];
		msbookrecord_t R = MSBook_Record(pPlayer, Q.Id.c_str());
		printf("TALK state %s %s", Q.Id.c_str(), States[R.State]);
		if (R.State == MSBOOK_ACTIVE)
		{
			int Have, Need;
			MSBook_Count(pPlayer, Q, R, Have, Need);
			printf(" at %s %d/%d", Q.Steps[MSBook_StepIndex(Q, R)].Id.c_str(), Have, Need);
		}
		printf(", finished %d\n", R.Times);
	}
	printf("TALK credits %d\n", (int)pPlayer->m_Gold);
	for (const std::string &Item : s_Items)
		printf("TALK item %s %d\n", Item.c_str(), MSTalk_ItemCount(pPlayer, Item.c_str()));
	std::string Rows = MSBook_Rows(pPlayer), Row;
	std::istringstream In(Rows);
	while (std::getline(In, Row))
		printf("TALK row %s\n", Row.c_str());
}

static void Problem(const char *pszText) { printf("TALK problem: %s\n", pszText); }
int MSTalkTest_Run(CBasePlayer *pPlayer, const char *pszFile)
{
	std::ifstream In(pszFile);
	if (!In)
	{
		printf("TALK no file %s\n", pszFile);
		return 2;
	}
	mstalkhost_t Host = {Show, Closed, Tell, QuestNews, NULL, ArpAnswer};
	g_MSTalkHost = Host;
	g_MSStoreOffer = Emptied;
	MSBook_Load(Problem);
	for (size_t i = 0; i < g_MSBook.NPCs.size(); i++) // each in a place of its own, whatever the map
		if (!MSHost_SpawnMonster(g_MSBook.NPCs[i].Script.c_str(), Vector(1000.0f * (i + 1), 0, 0), g_vecZero))
			printf("TALK no script for %s\n", g_MSBook.NPCs[i].Id.c_str());
	Time(0.5f);
	edict_t *pEdict = pPlayer->edict();
	pPlayer->m_Gold = 0;
	for (size_t q = 0; q < g_MSBook.Quests.size(); q++)
	{
		for (size_t s = 0; s < g_MSBook.Quests[q].Steps.size(); s++)
			if (!g_MSBook.Quests[q].Steps[s].Item.empty())
				s_Items.insert(g_MSBook.Quests[q].Steps[s].Item);
		for (size_t r = 0; r < g_MSBook.Quests[q].Reward.size(); r++)
			if (g_MSBook.Quests[q].Reward[r].What == msdealpart_t::GIVE_ITEM)
				s_Items.insert(g_MSBook.Quests[q].Reward[r].Name);
	}
	std::string Line;
	while (std::getline(In, Line))
	{
		while (!Line.empty() && (unsigned char)Line.back() <= ' ')
			Line.pop_back();
		if (Line.empty() || Line[0] == '#')
			continue;
		printf("TALK > %s\n", Line.c_str());
		std::istringstream Words(Line);
		std::string Do, A, B, C;
		Words >> Do >> A >> B >> C;
		const mstalkpage_t *pPage = MSTalk_Page(pPlayer);
		int Serial = pPage ? pPage->Serial : 0;
		if (Do == "map")
		{
			pPlayer->pev->origin = g_vecZero;
			Time(0.3f);
			gpGlobals->mapname = g_engfuncs.pfnAllocString(A.c_str());
		}
		else if (Do == "use")
		{
			CMSMonster *pNPC = Find(A);
			if (!pNPC)
				printf("TALK nobody is called %s\n", A.c_str());
			else
			{
				pPlayer->pev->origin = pNPC->pev->origin + Vector(-60, 0, 36);
				Time(0.2f);
				pNPC->Used(pPlayer, pPlayer, USE_TOGGLE, 0);
				Time(0.2f);
			}
		}
		else if (Do == "answer" || Do == "force")
		{
			bool Done = MSTalk_Answer(pPlayer, Serial, atoi(A.c_str()) - 1);
			if (!Done)
				printf("TALK nothing comes of it\n");
			else
				s_Before = Serial;
		}
		else if (Do == "key")
		{
			MSTalkKeys_Press(pPlayer, Serial, atoi(A.c_str()) - 1);
			const mstalkpage_t *pNow = MSTalk_Page(pPlayer);
			int Then = pNow ? pNow->Serial : 0;
			if (Then == Serial)
				printf("TALK nothing comes of it\n");
			MSTalkKeys_Press(pPlayer, Serial, atoi(A.c_str()) - 1);
			pNow = MSTalk_Page(pPlayer);
			if ((pNow ? pNow->Serial : 0) != Then)
				printf("TALK the second press was taken too\n");
			Time(0.5f);
		}
		else if (Do == "far" || Do == "dead")
		{
			Vector At = pPlayer->pev->origin;
			float Health = pEdict->v.health;
			if (Do == "far")
				pPlayer->pev->origin.y += 400;
			else
				pEdict->v.health = 0, pEdict->v.deadflag = DEAD_DEAD;
			MSTalkKeys_Press(pPlayer, Serial, atoi(A.c_str()) - 1);
			pPlayer->pev->origin = At;
			pEdict->v.health = Health;
			pEdict->v.deadflag = DEAD_NO;
			Time(0.5f);
		}
		else if (Do == "stale")
		{
			if (!MSTalk_Answer(pPlayer, s_Before, atoi(A.c_str()) - 1))
				printf("TALK nothing comes of it\n");
		}
		else if (Do == "leave")
			MSTalk_Leave(pPlayer);
		else if (Do == "walk")
		{
			pPlayer->pev->origin = pPlayer->pev->origin + Vector(0, 400, 0);
			Time(0.4f);
		}
		else if (Do == "back")
			pPlayer->pev->origin = pPlayer->pev->origin - Vector(0, 400, 0);
		else if (Do == "die" || Do == "live")
		{
			pEdict->v.deadflag = Do == "die" ? DEAD_DEAD : DEAD_NO;
			pEdict->v.health = Do == "die" ? 0 : 100;
			Time(0.4f);
		}
		else if (Do == "give")
		{
			s_Items.insert(A);
			if (A.substr(0, 4) == "arp:")
				s_ArpItems[Plain(A.c_str() + 4)] += atoi(B.c_str());
			else
				printf("TALK gets %d\n", MSInv_Give(pPlayer, A.c_str(), atoi(B.c_str())));
		}
		else if (Do == "credits")
			pPlayer->m_Gold = (int)pPlayer->m_Gold + atoi(A.c_str());
		else if (Do == "skill")
		{
			CStat *pStat = pPlayer->FindStat(MSTalk_SkillByName(pPlayer, A.c_str()));
			for (int i = 0; pStat && i < pStat->m_SubStats.size(); i++)
				pStat->m_SubStats[i].Value = atoi(B.c_str());
		}
		else if (Do == "arp")
		{
			if (A == "job" || A == "team" || A == "faction")
				s_ArpIs.insert(A + " " + Plain(B.c_str()));
			else
				s_ArpItems[Plain(A.c_str())] = atoi(B.c_str());
		}
		else if (Do == "kill")
			for (int i = 0; i < max(atoi(B.c_str()), 1); i++)
			{
				CMSMonster *pMonster = MSHost_SpawnMonster(A.c_str(), Vector(0, 5000, 0), g_vecZero);
				if (!pMonster)
				{
					printf("TALK no monster %s\n", A.c_str());
					break;
				}
				Time(0.2f);
				pMonster->m_PlayerDamage[0].dmgInTotal = 1;
				pMonster->Killed(pPlayer->pev, 0);
				pMonster->SUB_Remove();
			}
		else if (Do == "reach")
		{
			for (size_t i = 0; i < g_MSBook.Places.size(); i++)
				if (g_MSBook.Places[i].Id == A)
				{
					pPlayer->pev->origin = g_MSBook.Places[i].Origin - Vector(0, 0, pPlayer->pev->mins.z); // his feet are there
					Time(0.8f);
				}
		}
		else if (Do == "split") // the first stack of that item in two: so many in a new one
		{
			msstring Why;
			int Cell = 0;
			while (Cell < pPlayer->m_Inventory.size() && (pPlayer->m_Inventory[Cell].Count < 1 || pPlayer->m_Inventory[Cell].Kind != A.c_str()))
				Cell++;
			if (!MSInv_Split(pPlayer, Cell, atoi(B.c_str()), -1, Why))
				printf("TALK not split: %s\n", Why.c_str());
			printf("STACKS");
			for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
				if (pPlayer->m_Inventory[i].Count > 0 && pPlayer->m_Inventory[i].Kind == A.c_str())
					printf(" %d", pPlayer->m_Inventory[i].Count);
			printf("\n");
		}
		else if (Do == "full" || Do == "roomy")
		{
			s_Full = Do == "full";
			if (s_Full)
				for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
				{
					CBasePlayer::invcell_t &Cell = pPlayer->m_Inventory[i];
					if (Cell.Count)
						continue;
					Cell.Kind = "harness_filler";
					Cell.Count = 1;
				}
			else
			{
				for (int i = 0; i < pPlayer->m_Inventory.size(); i++)
					if (pPlayer->m_Inventory[i].Kind == "harness_filler")
						MSInv_LowerCell(pPlayer, i, 1);
				Time(21); // a reward that waits is tried again
			}
		}
		else if (Do == "rejoin")
		{
			MSTalk_Left(1);
			mslist<quest_t> Was = pPlayer->m_Quests;
			MSHost_CharacterSave(pPlayer);
			pPlayer->m_Quests.clearitems();
			MSHost_CharacterLoad(pPlayer);
			printf("TALK read again: %s\n", pPlayer->m_Quests.size() >= Was.size() && pPlayer->m_CharacterState == CHARSTATE_LOADED ? "the same" : "NOT THE SAME");
		}
		else if (Do == "show")
			State(pPlayer);
		else
			printf("TALK not understood\n");
	}
	return 0;
}
