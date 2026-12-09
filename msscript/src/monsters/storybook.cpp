// msscript: stories and their quests (storybook.h). Ours, host-free
#include "MSDLLHeaders.h"
#include "Script.h"
#include "msworld.h"
#include "Stats/statdefs.h"
#include "Stats/Stats.h"
#include "logfile.h"
#include "mshost.h"
#include "../character/character.h"
#include "../character/inventory.h"
#include "storybook.h"
#undef vector // the standard one here (talk.h)
#include <algorithm>
#include <time.h>

msstorybook_t g_MSBook;

#define QUEST_PREFIX "h9q_" // in m_Quests: "<state letter> <step> <count> <time> <times>"
#define NOTE_PREFIX "h9n_"	// in m_Quests: "1"
#define THINK_EVERY 0.5f
#define PAY_EVERY 20.0f // seconds between tries to pay a reward there is no room for
#define ROWS_QUESTS 5	// quests the objective panel shows, the latest first
#define ROWS_TEXT 380	// characters of all their rows

// ---- the files ---------------------------------------------------------------------------------

void MSBook_Clear() { g_MSBook = msstorybook_t(); }

// A line's words: "quoted ones" are one word. // ends the line
static std::vector<std::string> Words(const std::string &Line)
{
	std::vector<std::string> Out;
	for (size_t i = 0; i < Line.size();)
	{
		if ((unsigned char)Line[i] <= ' ')
		{
			i++;
			continue;
		}
		if (Line[i] == '/' && i + 1 < Line.size() && Line[i + 1] == '/')
			break;
		std::string Word;
		if (Line[i] == '"')
		{
			for (i++; i < Line.size() && Line[i] != '"'; i++)
				Word += Line[i];
			i++;
		}
		else
			for (; i < Line.size() && (unsigned char)Line[i] > ' '; i++)
				Word += Line[i];
		Out.push_back(Word);
	}
	return Out;
}
static bool IsId(const std::string &Id)
{
	for (size_t i = 0; i < Id.size(); i++)
		if (!islower((unsigned char)Id[i]) && !isdigit((unsigned char)Id[i]) && Id[i] != '_')
			return false;
	return !Id.empty() && Id.size() <= 32;
}
static bool HasNPC(const msstorybook_t &Book, const std::string &Id)
{
	for (size_t i = 0; i < Book.NPCs.size(); i++)
		if (Book.NPCs[i].Id == Id)
			return true;
	return false;
}

static bool Step(const std::string &Story, const std::vector<std::string> &W, msbookstep_t &S, std::string &Why)
{
	// step <step> <kind> <what> [...] "<text>"
	S.Id = W.size() > 1 ? W[1] : "";
	std::string Kind = W.size() > 2 ? W[2] : "";
	S.Count = 1;
	size_t Need = Kind == "bring" ? 7 : Kind == "kill" ? 6 : 5;
	if (W.size() != Need || !IsId(S.Id))
	{
		Why = "a step is: step <step> talk|reach|use <what> \"<text>\", step <step> bring <npc> <item> <count> \"<text>\" or step <step> kill <monster> <count> \"<text>\"";
		return false;
	}
	S.Text = W[Need - 1];
	S.What = Kind == "kill" ? W[3] : Story + "/" + W[3];
	if (Kind == "talk")
		S.Kind = msbookstep_t::TALK;
	else if (Kind == "bring")
	{
		S.Kind = msbookstep_t::BRING;
		S.Item = W[4];
		S.Count = atoi(W[5].c_str());
	}
	else if (Kind == "kill")
	{
		S.Kind = msbookstep_t::KILL;
		S.Count = atoi(W[4].c_str());
	}
	else if (Kind == "reach")
		S.Kind = msbookstep_t::REACH;
	else if (Kind == "use")
		S.Kind = msbookstep_t::USE;
	else
	{
		Why = "no step is called " + Kind;
		return false;
	}
	if (S.Count < 1)
	{
		Why = "a step's count is 1 or more";
		return false;
	}
	return true;
}

bool MSBook_Parse(const char *pszStory, const char *pszText, std::string &Why)
{
	msstorybook_t Book; // added to the others' when all of it is right
	std::string Story = pszStory;
	msbookquest_t *pQuest = NULL;
	int LineNum = 0;
	if (!IsId(Story))
	{
		Why = "a story's name is of small letters, digits and _";
		return false;
	}
	for (const char *p = pszText; *p && Why.empty();)
	{
		const char *pEnd = p + strcspn(p, "\r\n");
		std::vector<std::string> W = Words(std::string(p, pEnd));
		LineNum++;
		p = pEnd;
		if (*p == '\r')
			p++;
		if (*p == '\n')
			p++;
		if (W.empty())
			continue;
		const std::string &Do = W[0];
		if (Do == "story" && W.size() == 3)
		{
			if (W[1] != Story)
				Why = "the file's name is not the story's";
		}
		else if (Do == "npc" && W.size() == 3 && IsId(W[1]))
		{
			msbooknpc_t N = {Story + "/" + W[1], W[2], "stories/" + Story + "/" + W[1]};
			Book.NPCs.push_back(N);
		}
		else if (Do == "at" && W.size() == 7)
		{
			msbookspot_t S;
			S.NPC = Story + "/" + W[1];
			S.Script = "stories/" + S.NPC;
			S.Map = W[2];
			S.Origin = Vector(atof(W[3].c_str()), atof(W[4].c_str()), atof(W[5].c_str()));
			S.Yaw = atof(W[6].c_str());
			if (!HasNPC(Book, S.NPC))
				Why = "no npc line for " + W[1];
			Book.Spots.push_back(S);
		}
		else if (Do == "sound" && W.size() == 3)
		{
			msbooksound_t S = {Story + "/" + W[1], W[2]};
			if (!HasNPC(Book, S.NPC))
				Why = "no npc line for " + W[1];
			else if (S.File.size() > 58 || S.File.find("..") != std::string::npos || S.File[0] == '/')
				Why = "a sound is named as below sound/, in 58 characters at most";
			Book.Sounds.push_back(S);
		}
		else if (Do == "place" && W.size() == 8 && IsId(W[1]))
		{
			msbookplace_t P;
			P.Id = Story + "/" + W[1];
			P.Map = W[2];
			P.Origin = Vector(atof(W[3].c_str()), atof(W[4].c_str()), atof(W[5].c_str()));
			P.Radius = atof(W[6].c_str());
			P.Name = W[7];
			if (P.Radius <= 0)
				Why = "a place's radius is more than 0";
			Book.Places.push_back(P);
		}
		else if (Do == "quest" && W.size() == 3 && IsId(W[1]))
		{
			msbookquest_t Q;
			Q.Id = Story + "." + W[1];
			Q.Story = Story;
			Q.Title = W[2];
			Q.Repeat = msbookquest_t::ONCE;
			Q.Wait = 0;
			for (size_t i = 0; i < Book.Quests.size(); i++)
				if (Book.Quests[i].Id == Q.Id)
					Why = "two quests are called " + W[1];
			Book.Quests.push_back(Q);
			pQuest = &Book.Quests.back();
		}
		else if (Do == "repeat" && pQuest && W.size() >= 2)
		{
			pQuest->Repeat = W[1] == "wait" ? msbookquest_t::WAIT : W[1] == "always" ? msbookquest_t::ALWAYS : msbookquest_t::ONCE;
			pQuest->Wait = W.size() > 2 ? atoi(W[2].c_str()) : 0;
			if ((W[1] != "once" && W[1] != "always" && W[1] != "wait") || (W[1] == "wait" && pQuest->Wait < 1))
				Why = "repeat is once, always or wait <seconds>";
		}
		else if (Do == "step" && pQuest)
		{
			msbookstep_t S;
			if (Step(Story, W, S, Why))
			{
				for (size_t i = 0; i < pQuest->Steps.size(); i++)
					if (pQuest->Steps[i].Id == S.Id)
						Why = "two steps are called " + S.Id;
				pQuest->Steps.push_back(S);
			}
		}
		else if (Do == "reward" && pQuest && ((W.size() == 3 && W[1] == "credits") || (W.size() == 4 && (W[1] == "item" || W[1] == "xp"))))
		{
			msdealpart_t R;
			R.What = W[1] == "credits" ? msdealpart_t::GIVE_CREDITS : W[1] == "item" ? msdealpart_t::GIVE_ITEM : msdealpart_t::GIVE_XP;
			R.Name = W.size() == 4 ? W[2] : "";
			R.Count = atoi(W.back().c_str());
			if (R.Count < 1)
				Why = "a reward is 1 or more";
			pQuest->Reward.push_back(R);
		}
		else
			Why = "not understood: " + Do;
	}
	if (!Why.empty())
	{
		Why = "line " + std::to_string(LineNum) + ": " + Why;
		return false;
	}
	for (size_t q = 0; q < Book.Quests.size(); q++)
	{
		msbookquest_t &Q = Book.Quests[q];
		if (Q.Steps.empty())
			Why = "quest " + Q.Id + " has no step";
		for (size_t s = 0; s < Q.Steps.size(); s++)
		{
			msbookstep_t &S = Q.Steps[s];
			bool Found = S.Kind == msbookstep_t::KILL;
			if (S.Kind == msbookstep_t::REACH)
				for (size_t i = 0; i < Book.Places.size(); i++)
					Found |= Book.Places[i].Id == S.What;
			else if (!Found)
				Found = HasNPC(Book, S.What);
			if (!Found)
				Why = "quest " + Q.Id + ", step " + S.Id + ": the story has no " + S.What.substr(Story.size() + 1);
		}
	}
	if (!Why.empty())
		return false;
	g_MSBook.Stories.push_back(Story);
	g_MSBook.NPCs.insert(g_MSBook.NPCs.end(), Book.NPCs.begin(), Book.NPCs.end());
	g_MSBook.Spots.insert(g_MSBook.Spots.end(), Book.Spots.begin(), Book.Spots.end());
	g_MSBook.Sounds.insert(g_MSBook.Sounds.end(), Book.Sounds.begin(), Book.Sounds.end());
	g_MSBook.Places.insert(g_MSBook.Places.end(), Book.Places.begin(), Book.Places.end());
	g_MSBook.Quests.insert(g_MSBook.Quests.end(), Book.Quests.begin(), Book.Quests.end());
	return true;
}

static bool ReadFile(const char *pszPath, std::string &Text)
{
	char szPath[128];
	_snprintf(szPath, sizeof(szPath) - 1, "%s", pszPath);
	szPath[sizeof(szPath) - 1] = 0;
	int Length = 0;
	byte *pData = LOAD_FILE_FOR_ME(szPath, &Length);
	if (!pData)
		return false;
	Text.assign((const char *)pData, Length);
	FREE_FILE(pData);
	return true;
}
void MSBook_Load(void (*Problem)(const char *pszText))
{
	MSBook_Clear();
	std::string List, Text, Why;
	if (!ReadFile("msscript/stories.txt", List))
		return; // no story on this server
	for (size_t At = 0; At < List.size();)
	{
		size_t End = List.find_first_of("\r\n", At);
		if (End == std::string::npos)
			End = List.size();
		std::vector<std::string> W = Words(List.substr(At, End - At));
		At = End + 1;
		if (W.empty())
			continue;
		const std::string &Story = W[0];
		Why = "";
		if (std::find(g_MSBook.Stories.begin(), g_MSBook.Stories.end(), Story) != g_MSBook.Stories.end())
			continue;
		if (!IsId(Story))
			Why = "a story's name is of small letters, digits and _";
		else if (!ReadFile(("msscript/stories/" + Story + ".txt").c_str(), Text))
			Why = "there is no msscript/stories/" + Story + ".txt";
		else
			MSBook_Parse(Story.c_str(), Text.c_str(), Why);
		if (!Why.empty() && Problem)
			Problem(("story " + Story + " is left out: " + Why).c_str());
	}
}

// ---- what a character has begun and done -------------------------------------------------------

static msstring *Entry(CBasePlayer *pPlayer, const std::string &Name)
{
	for (int i = 0; i < pPlayer->m_Quests.size(); i++)
		if (pPlayer->m_Quests[i].Name == Name.c_str())
			return &pPlayer->m_Quests[i].Data;
	return NULL;
}
static void SetEntry(CBasePlayer *pPlayer, const std::string &Name, const char *pszData) // NULL: gone
{
	for (int i = 0; i < pPlayer->m_Quests.size(); i++)
		if (pPlayer->m_Quests[i].Name == Name.c_str())
		{
			if (pszData)
				pPlayer->m_Quests[i].Data = pszData;
			else
				pPlayer->m_Quests.erase(i);
			return;
		}
	if (!pszData)
		return;
	quest_t New;
	New.Name = Name.c_str();
	New.Data = pszData;
	pPlayer->m_Quests.add(New);
}

msbookquest_t *MSBook_Quest(const char *pszId)
{
	for (size_t i = 0; i < g_MSBook.Quests.size(); i++)
		if (!stricmp(g_MSBook.Quests[i].Id.c_str(), pszId))
			return &g_MSBook.Quests[i];
	return NULL;
}
static const char s_States[] = "nardf";
static msbookrecord_t ReadRecord(const char *pszData)
{
	msbookrecord_t R = {MSBOOK_NONE, "", 0, 0, 0};
	char State = 0, szStep[40] = "";
	if (!pszData || sscanf(pszData, "%c %39s %d %ld %d", &State, szStep, &R.Count, &R.Time, &R.Times) < 5)
		return R;
	const char *pState = strchr(s_States, State);
	R.State = State && pState ? (msbookstate_e)(pState - s_States) : MSBOOK_NONE;
	R.Step = szStep;
	return R;
}
msbookrecord_t MSBook_Record(CBasePlayer *pPlayer, const char *pszQuest)
{
	msstring *pData = Entry(pPlayer, std::string(QUEST_PREFIX) + pszQuest);
	return ReadRecord(pData ? pData->c_str() : NULL);
}
static void SetRecord(CBasePlayer *pPlayer, const std::string &Quest, const msbookrecord_t &R)
{
	char sz[128];
	_snprintf(sz, sizeof(sz) - 1, "%c %s %d %ld %d", s_States[R.State], R.Step.empty() ? "-" : R.Step.c_str(), R.Count, R.Time, R.Times);
	sz[sizeof(sz) - 1] = 0;
	SetEntry(pPlayer, QUEST_PREFIX + Quest, sz);
}
int MSBook_StepIndex(const msbookquest_t &Quest, const msbookrecord_t &Record)
{
	for (size_t i = 0; i < Quest.Steps.size(); i++)
		if (Quest.Steps[i].Id == Record.Step)
			return (int)i;
	return 0;
}
bool MSBook_CanStart(CBasePlayer *pPlayer, const char *pszQuest)
{
	msbookquest_t *pQuest = MSBook_Quest(pszQuest);
	if (!pQuest || pPlayer->m_CharacterState != CHARSTATE_LOADED)
		return false;
	msbookrecord_t R = MSBook_Record(pPlayer, pszQuest);
	if (R.State == MSBOOK_NONE || (R.State == MSBOOK_FAILED && pQuest->Repeat != msbookquest_t::WAIT))
		return true;
	if (R.State == MSBOOK_ACTIVE || R.State == MSBOOK_REWARD || pQuest->Repeat == msbookquest_t::ONCE)
		return false;
	long Now = (long)time(NULL);
	return pQuest->Repeat == msbookquest_t::ALWAYS || Now < R.Time || Now - R.Time >= pQuest->Wait;
}
// The running step, when it is done at this NPC or thing
static msbookstep_t *StepHere(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszQuest)
{
	msbookquest_t *pQuest = MSBook_Quest(pszQuest);
	msbookrecord_t R = MSBook_Record(pPlayer, pszQuest);
	if (!pQuest || !pNPC || R.State != MSBOOK_ACTIVE)
		return NULL;
	msbookstep_t &S = pQuest->Steps[MSBook_StepIndex(*pQuest, R)];
	if (S.Kind != msbookstep_t::TALK && S.Kind != msbookstep_t::BRING && S.Kind != msbookstep_t::USE)
		return NULL;
	return stricmp(pNPC->m_ScriptName.c_str(), ("stories/" + S.What).c_str()) ? NULL : &S;
}
bool MSBook_Ready(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszQuest)
{
	msbookstep_t *pStep = StepHere(pNPC, pPlayer, pszQuest);
	return pStep && (pStep->Kind != msbookstep_t::BRING || MSTalk_ItemCount(pPlayer, pStep->Item.c_str()) >= pStep->Count);
}
bool MSBook_Note(CBasePlayer *pPlayer, const char *pszName) { return Entry(pPlayer, std::string(NOTE_PREFIX) + pszName) != NULL; }

void MSBook_Count(CBasePlayer *pPlayer, const msbookquest_t &Quest, const msbookrecord_t &Record, int &Have, int &Need)
{
	const msbookstep_t &S = Quest.Steps[MSBook_StepIndex(Quest, Record)];
	Need = S.Count;
	Have = S.Kind == msbookstep_t::KILL ? Record.Count : S.Kind == msbookstep_t::BRING ? MSTalk_ItemCount(pPlayer, S.Item.c_str()) : 0;
	Have = min(Have, Need);
}

// ---- deals -------------------------------------------------------------------------------------

struct news_t
{
	int Player, Kind, Have, Need;
	std::string Text;
};
static std::vector<news_t> s_News;

static void News(CBasePlayer *pPlayer, int Kind, const std::string &Text, int Have = 0, int Need = 0)
{
	news_t N = {pPlayer->entindex(), Kind, Have, Need, Text};
	s_News.push_back(N);
}

bool MSBook_Check(CMSMonster *pNPC, CBasePlayer *pPlayer, const msdealpart_t &Part, std::vector<msdealpart_t> &Takes, std::string &Why)
{
	msbookquest_t *pQuest = MSBook_Quest(Part.Name.c_str());
	if (!pQuest)
	{
		Why = "There is no such quest.";
		MSErrorConsoleText("talk.quest", UTIL_VarArgs("Script: %s: no quest %s\n", pNPC ? pNPC->m_ScriptName.c_str() : "", Part.Name.c_str()));
		return false;
	}
	msbookrecord_t R = MSBook_Record(pPlayer, Part.Name.c_str());
	if (Part.Do == "start")
	{
		if (MSBook_CanStart(pPlayer, Part.Name.c_str()))
			return true;
		Why = R.State == MSBOOK_ACTIVE || R.State == MSBOOK_REWARD ? "You are already on that." : pQuest->Repeat == msbookquest_t::WAIT ? "Not yet: come back later." : "You have done that already.";
		return false;
	}
	if (Part.Do == "paid")
		return R.State == MSBOOK_REWARD;
	if (Part.Do == "finish" || Part.Do == "fail")
	{
		if (R.State != MSBOOK_ACTIVE)
			Why = "You are not on that.";
		return R.State == MSBOOK_ACTIVE;
	}
	msbookstep_t *pStep = StepHere(pNPC, pPlayer, Part.Name.c_str());
	if (!pStep || (pStep->Kind == msbookstep_t::USE) != (Part.Do == "used"))
	{
		Why = "That is not what you have to do now.";
		return false;
	}
	if (pStep->Kind == msbookstep_t::BRING)
	{
		msdealpart_t Take;
		Take.What = msdealpart_t::TAKE_ITEM;
		Take.Name = pStep->Item;
		Take.Count = pStep->Count;
		Takes.push_back(Take);
	}
	return true;
}

static void NextStep(CBasePlayer *pPlayer, msbookquest_t &Quest, msbookrecord_t R)
{
	int i = MSBook_StepIndex(Quest, R) + 1;
	R.Count = 0;
	if (i < (int)Quest.Steps.size())
	{
		R.Step = Quest.Steps[i].Id;
		News(pPlayer, MSBOOK_NEWS_NEW, Quest.Title + ": " + Quest.Steps[i].Text);
	}
	else
		R.State = MSBOOK_REWARD;
	SetRecord(pPlayer, Quest.Id, R);
}

void MSBook_Apply(CMSMonster *pNPC, CBasePlayer *pPlayer, const msdealpart_t &Part)
{
	if (Part.What == msdealpart_t::NOTE)
	{
		SetEntry(pPlayer, NOTE_PREFIX + Part.Name, Part.Count ? "1" : NULL);
		return;
	}
	msbookquest_t *pQuest = MSBook_Quest(Part.Name.c_str());
	if (!pQuest)
		return;
	msbookrecord_t R = MSBook_Record(pPlayer, Part.Name.c_str());
	if (Part.Do == "start")
	{
		R.State = MSBOOK_ACTIVE;
		R.Step = pQuest->Steps[0].Id;
		R.Count = 0;
		R.Time = (long)time(NULL);
		News(pPlayer, MSBOOK_NEWS_NEW, pQuest->Title + ": " + pQuest->Steps[0].Text);
	}
	else if (Part.Do == "advance" || Part.Do == "used")
	{
		NextStep(pPlayer, *pQuest, R);
		return;
	}
	else if (Part.Do == "finish")
		R.State = MSBOOK_REWARD;
	else if (Part.Do == "fail")
	{
		R.State = MSBOOK_FAILED;
		R.Time = (long)time(NULL);
		News(pPlayer, MSBOOK_NEWS_FAILED, pQuest->Title);
	}
	else if (Part.Do == "paid")
	{
		R.State = MSBOOK_DONE;
		R.Time = (long)time(NULL);
		R.Times++;
		std::string Text = pQuest->Title, Paid;
		for (size_t i = 0; i < pQuest->Reward.size(); i++)
		{
			msdealpart_t &P = pQuest->Reward[i];
			Paid += (i ? ", " : "") + std::to_string(P.Count) + (P.What == msdealpart_t::GIVE_CREDITS ? " credits" : P.What == msdealpart_t::GIVE_XP ? " experience" : " x " + MSTalk_ItemName(P.Name.c_str()));
		}
		News(pPlayer, MSBOOK_NEWS_DONE, Paid.empty() ? Text : Text + " (" + Paid + ")");
	}
	SetRecord(pPlayer, pQuest->Id, R);
}

// Every quest of the player's whose steps are all done is paid: the reward and the quest's end are one deal
static void PayAll(CBasePlayer *pPlayer, bool Quiet)
{
	for (size_t q = 0; q < g_MSBook.Quests.size(); q++)
	{
		msbookquest_t &Quest = g_MSBook.Quests[q];
		if (MSBook_Record(pPlayer, Quest.Id.c_str()).State != MSBOOK_REWARD)
			continue;
		std::vector<msdealpart_t> Parts = Quest.Reward;
		msdealpart_t Paid;
		Paid.What = msdealpart_t::QUEST;
		Paid.Do = "paid";
		Paid.Name = Quest.Id;
		Paid.Count = 1;
		Parts.push_back(Paid);
		std::string Why;
		if (!MSTalk_Deal(NULL, pPlayer, Parts, Why) && g_MSTalkHost.Tell && !Quiet)
			g_MSTalkHost.Tell(pPlayer, (Quest.Title + ": your reward waits. " + Why).c_str());
	}
}

static float s_NextPay[MAXPLAYERS + 1];
static int s_Committing;
void MSBook_Commit(CBasePlayer *pPlayer, bool Quiet)
{
	std::vector<news_t> News;
	News.swap(s_News);
	for (size_t i = 0; i < News.size(); i++)
		if (g_MSTalkHost.QuestNews && News[i].Player == pPlayer->entindex())
			g_MSTalkHost.QuestNews(pPlayer, News[i].Kind, News[i].Text.c_str(), News[i].Have, News[i].Need);
	if (s_Committing) // the deal that pays comes here too
		return;
	s_Committing++;
	PayAll(pPlayer, Quiet);
	s_Committing--;
	s_NextPay[pPlayer->entindex()] = gpGlobals->time + PAY_EVERY;
}
void MSBook_Discard() { s_News.clear(); }

// ---- the world ---------------------------------------------------------------------------------

static bool IsKind(CMSMonster *pMonster, const std::string &Kind)
{
	if (Kind == "any")
		return true;
	if (!strnicmp(Kind.c_str(), "race:", 5))
		return !stricmp(pMonster->m_Race, Kind.c_str() + 5);
	const char *pszScript = pMonster->m_ScriptName.c_str();
	return Kind[Kind.size() - 1] == '*' ? !strnicmp(pszScript, Kind.c_str(), Kind.size() - 1) : !stricmp(pszScript, Kind.c_str());
}

void MSBook_Killed(CMSMonster *pMonster, entvars_t *pevAttacker)
{
	if (g_MSBook.Quests.empty() || !pMonster->m_ScriptName)
		return;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (!pEnt || !pEnt->IsPlayer() || (pMonster->m_PlayerDamage[idx - 1].dmgInTotal <= 0 && pevAttacker != pEnt->pev))
			continue;
		CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
		if (pPlayer->m_CharacterState != CHARSTATE_LOADED)
			continue;
		bool Moved = false;
		for (size_t q = 0; q < g_MSBook.Quests.size(); q++)
		{
			msbookquest_t &Quest = g_MSBook.Quests[q];
			msbookrecord_t R = MSBook_Record(pPlayer, Quest.Id.c_str());
			if (R.State != MSBOOK_ACTIVE)
				continue;
			msbookstep_t &S = Quest.Steps[MSBook_StepIndex(Quest, R)];
			if (S.Kind != msbookstep_t::KILL || !IsKind(pMonster, S.What))
				continue;
			Moved = true;
			R.Step = S.Id;
			R.Count++;
			if (R.Count >= S.Count)
				NextStep(pPlayer, Quest, R);
			else
			{
				SetRecord(pPlayer, Quest.Id, R);
				News(pPlayer, MSBOOK_NEWS_STEP, Quest.Title + ": " + S.Text, R.Count, S.Count);
			}
		}
		if (Moved)
			MSBook_Commit(pPlayer);
	}
}

void MSBook_Used(CMSMonster *pThing, CBasePlayer *pPlayer)
{
	for (size_t q = 0; q < g_MSBook.Quests.size(); q++)
	{
		msbookstep_t *pStep = StepHere(pThing, pPlayer, g_MSBook.Quests[q].Id.c_str());
		if (!pStep || pStep->Kind != msbookstep_t::USE)
			continue;
		msdealpart_t Part;
		Part.What = msdealpart_t::QUEST;
		Part.Do = "used";
		Part.Name = g_MSBook.Quests[q].Id;
		Part.Count = 1;
		std::string Why;
		MSTalk_Deal(pThing, pPlayer, std::vector<msdealpart_t>(1, Part), Why);
	}
}

void MSBook_Think()
{
	static float s_Next;
	if (s_Next > gpGlobals->time + THINK_EVERY * 2) // a new map's clock
	{
		s_Next = 0;
		memset(s_NextPay, 0, sizeof(s_NextPay));
	}
	if (gpGlobals->time < s_Next || g_MSBook.Quests.empty())
		return;
	s_Next = gpGlobals->time + THINK_EVERY;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBaseEntity *pEnt = MSHost_Entity(idx);
		CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
		if (!pPlayer || pPlayer->m_CharacterState != CHARSTATE_LOADED || pPlayer->pev->deadflag != DEAD_NO || pPlayer->pev->health <= 0 || MSHost_OutOfPlay(pPlayer->pev))
			continue;
		bool Moved = false, Owed = false;
		std::vector<std::string> Running; // a step that ends changes m_Quests
		for (int i = 0; i < pPlayer->m_Quests.size(); i++)
			if (!strncmp(pPlayer->m_Quests[i].Name.c_str(), QUEST_PREFIX, strlen(QUEST_PREFIX)))
			{
				char State = pPlayer->m_Quests[i].Data.c_str()[0];
				Owed |= State == s_States[MSBOOK_REWARD];
				if (State == s_States[MSBOOK_ACTIVE])
					Running.push_back(pPlayer->m_Quests[i].Name.c_str() + strlen(QUEST_PREFIX));
			}
		Vector Feet = pPlayer->pev->origin + Vector(0, 0, pPlayer->pev->mins.z); // as msscript_story here says a place
		for (size_t i = 0; i < Running.size(); i++)
		{
			msbookquest_t *pQuest = MSBook_Quest(Running[i].c_str());
			if (!pQuest)
				continue; // of a story that is not played here
			msbookrecord_t R = MSBook_Record(pPlayer, Running[i].c_str());
			msbookstep_t &S = pQuest->Steps[MSBook_StepIndex(*pQuest, R)];
			if (S.Kind != msbookstep_t::REACH)
				continue;
			for (size_t p = 0; p < g_MSBook.Places.size(); p++)
			{
				msbookplace_t &Place = g_MSBook.Places[p];
				if (Place.Id != S.What || stricmp(Place.Map.c_str(), STRING(gpGlobals->mapname)) || (Feet - Place.Origin).Length() > Place.Radius)
					continue;
				R.Step = S.Id;
				NextStep(pPlayer, *pQuest, R);
				Moved = true;
				break;
			}
		}
		if (Moved || (Owed && gpGlobals->time >= s_NextPay[idx]))
			MSBook_Commit(pPlayer, !Moved); // the panel says that a reward waits: no word each time it is tried again
	}
}

std::string MSBook_Rows(CBasePlayer *pPlayer)
{
	std::string Rows;
	if (!pPlayer || pPlayer->m_CharacterState != CHARSTATE_LOADED)
		return Rows;
	std::vector<std::pair<long, msbookquest_t *>> Running;
	for (size_t q = 0; q < g_MSBook.Quests.size(); q++)
	{
		msbookrecord_t R = MSBook_Record(pPlayer, g_MSBook.Quests[q].Id.c_str());
		if (R.State == MSBOOK_ACTIVE || R.State == MSBOOK_REWARD)
			Running.push_back(std::make_pair(-R.Time, &g_MSBook.Quests[q]));
	}
	std::stable_sort(Running.begin(), Running.end(), [](const std::pair<long, msbookquest_t *> &a, const std::pair<long, msbookquest_t *> &b) { return a.first < b.first; });
	for (size_t i = 0; i < Running.size() && i < ROWS_QUESTS; i++)
	{
		msbookquest_t &Quest = *Running[i].second;
		msbookrecord_t R = MSBook_Record(pPlayer, Quest.Id.c_str());
		std::string Row = "O" + Quest.Title + ": ";
		if (R.State == MSBOOK_REWARD)
			Row += "make room for your reward\n";
		else
		{
			int Have, Need;
			MSBook_Count(pPlayer, Quest, R, Have, Need);
			Row += Quest.Steps[MSBook_StepIndex(Quest, R)].Text + "\n";
			if (Need > 1)
				Row += "C" + std::to_string(Have) + "/" + std::to_string(Need) + "\n";
		}
		if (Rows.size() + Row.size() > ROWS_TEXT)
			break;
		Rows += Row;
	}
	return Rows;
}

// ---- Classic's quest data ----------------------------------------------------------------------

static bool Reserved(const char *pszName) { return !strnicmp(pszName, "h9", 2) || !stricmp(pszName, "BODY") || !stricmp(pszName, "CALLING"); }
bool MSBook_ScriptData(CBasePlayer *pPlayer, const char *pszName, const char *pszData)
{
	if (!pPlayer || !*pszName || Reserved(pszName))
		return false;
	SetEntry(pPlayer, pszName, pszData);
	return true;
}
const char *MSBook_ScriptRead(CBasePlayer *pPlayer, const char *pszName)
{
	msstring *pData = pPlayer ? Entry(pPlayer, pszName) : NULL;
	return pData ? pData->c_str() : "0";
}
