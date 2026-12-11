// msscript: the stories a server plays (src/monsters/storybook.h says what their files are): their NPCs put into the map, the
// quests kept going, and the running ones shown to each player in the objective panel (strike.cpp sends it).
//
// msscript_stories (1): 0 and there is no such NPC and no quest; 1 and they are back, both at once. Their models and sounds are
// precached either way, as a server's configuration may run after the map's start; with no msscript/stories.txt nothing is. What characters have begun stays in their files.
//
// For the players: /quests in chat, ms_quests in the console: the running quests, in words.
// For the server's console:
//   msscript_story                            the stories, quests and NPCs of this map
//   msscript_story here <player>              where he stands, as a line for the maker (map, x y z, yaw)
//   msscript_story talk <player>              the line and the answers he has open
//   msscript_story quests <player>            what his character has begun and done
//   msscript_story <start|finish|fail|forget> <player> <story.quest>
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "mshost.h"
#include "../character/character.h"
#include "../character/inventory.h"
#include "../monsters/storybook.h"
#undef vector
#include "eventlog.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp

CBaseEntity *MSHost_Entity(int idx);
extern DLL_GLOBAL bool g_fInPrecache;
bool MSDialog_Command(edict_t *pEdict);											  // dialog.cpp
void MSDialog_Precache(const char *pszSound);									  // dialog.cpp
bool MSProbe_Bots();											  // monprobe.cpp
bool MSChests_Use(CBasePlayer *pPlayer, const Vector &Eyes); // chests.cpp: the use key
void MSStrike_ListTo(edict_t *pEdict);																  // strike.cpp: the panel's list again
bool MSStrike_PopupTo(edict_t *pEdict, int Kind, const char *pszText, int Have, int Need); // false: the game has no panel

#define NPC_EVERY 5.0f	 // seconds between looks whether the map's NPCs stand where they should
#define ROWS_EVERY 1.0f	 // between looks whether a player's rows have changed
#define HINT_EVERY 0.4f	 // between looks whom a player stands before
#define HINT_REACH 112.0f // as the use key reaches (chests.cpp)
#define LIST_MOST 511	 // characters of the panel's list

static cvar_t s_On = {"msscript_stories", "1", FCVAR_SERVER};

struct spotted_t
{
	EHANDLE NPC;
};
static msstorybook_t s_Aside;			 // the book while msscript_stories is 0
static std::vector<int> s_Here;			 // this map's spots, as entries of g_MSBook.Spots
static std::vector<spotted_t> s_Standing; // and who stands there
static float s_NextNPC, s_NextRows, s_NextHint;
struct quester_t
{
	std::string Rows;  // as last sent
	std::string Who;   // whose they were
	int Hinted;		   // the NPC he was told about, its entity
};
static quester_t s_Player[MAXPLAYERS + 1];

static CBasePlayer *QuestPlayer(int idx)
{
	CBaseEntity *pEnt = idx >= 1 && idx <= MAXPLAYERS && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	return pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
}

static void Problem(const char *pszText) { SERVER_PRINT(UTIL_VarArgs("msscript: %s\n", pszText)); }

void MSQuests_MapStart() // while the engine takes precaches, once the mode is decided
{
	MSBook_Clear();
	s_Aside = msstorybook_t();
	s_Here.clear();
	s_Standing.clear();
	s_NextNPC = s_NextRows = s_NextHint = 0;
	for (int i = 0; i <= MAXPLAYERS; i++)
		s_Player[i] = quester_t();
	if (!MSHost_Adventure())
		return;
	MSBook_Load(Problem);
	std::vector<std::string> Done;
	for (size_t i = 0; i < g_MSBook.Spots.size(); i++)
	{
		msbookspot_t &Spot = g_MSBook.Spots[i];
		if (stricmp(Spot.Map.c_str(), STRING(gpGlobals->mapname)))
			continue;
		bool Known = false;
		for (size_t d = 0; d < Done.size(); d++)
			Known |= Done[d] == Spot.Script;
		if (!Known)
		{
			g_fInPrecache = true; // as the map's start precaches each monster (world.cpp)
			MSHost_SpawnMonster(Spot.Script.c_str(), g_vecZero, g_vecZero);
			g_fInPrecache = false;
			Done.push_back(Spot.Script);
		}
		s_Here.push_back((int)i);
	}
	s_Standing.resize(s_Here.size());
	for (size_t i = 0; i < g_MSBook.Sounds.size(); i++)
		if (std::find(Done.begin(), Done.end(), "stories/" + g_MSBook.Sounds[i].NPC) != Done.end())
			MSDialog_Precache(g_MSBook.Sounds[i].File.c_str());
	// The items the quests give and take, so that none is read for the first time in the middle of the game
	for (size_t q = 0; q < g_MSBook.Quests.size(); q++)
	{
		msbookquest_t &Quest = g_MSBook.Quests[q];
		for (size_t i = 0; i < Quest.Steps.size(); i++)
			if (!Quest.Steps[i].Item.empty() && strnicmp(Quest.Steps[i].Item.c_str(), "arp:", 4) && !MSItem_Kind(Quest.Steps[i].Item.c_str()))
				Problem(("quest " + Quest.Id + ": there is no item " + Quest.Steps[i].Item).c_str());
		for (size_t i = 0; i < Quest.Reward.size(); i++)
			if (Quest.Reward[i].What == msdealpart_t::GIVE_ITEM && strnicmp(Quest.Reward[i].Name.c_str(), "arp:", 4) && !MSItem_Kind(Quest.Reward[i].Name.c_str()))
				Problem(("quest " + Quest.Id + ": there is no item " + Quest.Reward[i].Name).c_str());
	}
	if (g_MSBook.Stories.size())
		SERVER_PRINT(UTIL_VarArgs("msscript: %d stories, %d quests, %d NPCs on this map\n", (int)g_MSBook.Stories.size(), (int)g_MSBook.Quests.size(), (int)s_Here.size()));
}
void MSQuests_MapEnd()
{
	MSTalk_Reset();
	s_Here.clear();
	s_Standing.clear();
	s_Aside = msstorybook_t();
	MSBook_Clear();
}
void MSQuests_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		s_Player[idx] = quester_t();
}

// Where an NPC's feet go: on the floor under its spot, found from up to FLOOR_REACH above (no higher than the ceiling) to as far below,
// so that a spot written at the foot of steps or a raised floor still stands it on them; the spot itself when no floor is found
#define FLOOR_REACH 96.0f
static const char s_TalkMark[] = "ms_talk"; // in the noise1 of a story's NPC (MAKE_STRING: the plugin's own text, good on every map)
static Vector OnFloor(const Vector &At)
{
	// a spot inside a step or a raised floor of the world: from the first open point above it
	Vector Start = At;
	for (float Lift = 8; Lift <= FLOOR_REACH && POINT_CONTENTS(Start) == CONTENTS_SOLID; Lift += 8)
		Start = At + Vector(0, 0, Lift);
	TraceResult Up, Down;
	TRACE_LINE(Start + Vector(0, 0, 1), At + Vector(0, 0, FLOOR_REACH), ignore_monsters, NULL, &Up);
	Vector From = Up.vecEndPos - Vector(0, 0, 1);
	TRACE_LINE(From, At - Vector(0, 0, FLOOR_REACH), ignore_monsters, NULL, &Down);
	if (Down.fStartSolid || Down.fAllSolid || Down.flFraction >= 1.0f)
		return At;
	return Down.vecEndPos;
}

// A player model's origin is in its middle, PLAYER_MID above its feet, where a monster's is at its feet: an NPC that wears one is raised by
// that much, its box with it, so that it stands on the floor and is not drawn half in it
#define PLAYER_MID 36.0f
static void StandOn(CMSMonster *pNPC, const Vector &Feet)
{
	const char *pszModel = pNPC->pev->model ? STRING(pNPC->pev->model) : "";
	if (strnicmp(pszModel, "models/player/", 14))
		return;
	Vector Mins = pNPC->pev->mins, Maxs = pNPC->pev->maxs;
	UTIL_SetSize(pNPC->pev, Vector(Mins.x, Mins.y, Mins.z - PLAYER_MID), Vector(Maxs.x, Maxs.y, Maxs.z - PLAYER_MID));
	UTIL_SetOrigin(pNPC->pev, Feet + Vector(0, 0, PLAYER_MID));
}

// The map's NPCs, each put back where it belongs when it is gone. Nothing hurts them: their scripts say invincible, and the
// game's own guns and blasts find nothing to hurt
static void Stand()
{
	for (size_t i = 0; i < s_Here.size(); i++)
	{
		CBaseEntity *pEnt = s_Standing[i].NPC;
		if (pEnt && pEnt->IsMSMonster() && pEnt->IsAlive() && !FBitSet(pEnt->pev->flags, FL_KILLME))
			continue;
		if (pEnt)
			UTIL_Remove(pEnt);
		msbookspot_t &Spot = g_MSBook.Spots[s_Here[i]];
		Vector Feet = OnFloor(Spot.Origin);
		CMSMonster *pNPC = MSHost_SpawnMonster(Spot.Script.c_str(), Feet, Vector(0, Spot.Yaw, 0));
		if (pNPC)
			StandOn(pNPC, Feet);
		s_Standing[i].NPC = pNPC;
		if (!pNPC)
		{
			Problem(("there is no script for " + Spot.NPC).c_str());
			s_Here.erase(s_Here.begin() + i);
			s_Standing.erase(s_Standing.begin() + i);
			i--;
		}
	}
	for (size_t i = 0; i < s_Standing.size(); i++)
		if (CBaseEntity *pEnt = s_Standing[i].NPC)
		{
			pEnt->pev->takedamage = DAMAGE_NO;
			SetBits(pEnt->pev->flags, FL_GODMODE);
			pEnt->pev->noise1 = MAKE_STRING(s_TalkMark); // Apollo RP's plaque: its name (noise2, botfoes.cpp) and "press use to talk"
		}
}

// H9: Apollo RP's look-at plaque runs on this map: ARP_Core is there (its cvar) and plays here (a roleplay map, or an adventure map it joins)
static bool ArpPlaque()
{
	cvar_t *pOn = CVAR_GET_POINTER("arp_h9_plaque_level");
	return pOn && (MSHost_Mode() == MSMODE_RP || CVAR_GET_FLOAT("arp_h9_adventure_on") > 0);
}

// Whoever steps up to one of them and looks at it is told the key
static void Hints()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = QuestPlayer(idx);
		if (!pPlayer || pPlayer->m_CharacterState != CHARSTATE_LOADED || pPlayer->pev->deadflag != DEAD_NO || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) || MSTalk_With(pPlayer))
			continue;
		Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs;
		int Before = 0;
		for (size_t i = 0; i < s_Standing.size() && !Before; i++)
		{
			CBaseEntity *pEnt = s_Standing[i].NPC;
			Vector To = pEnt ? pEnt->Center() - Eyes : g_vecZero;
			if (!pEnt || To.Length() > HINT_REACH)
				continue;
			UTIL_MakeVectors(pPlayer->pev->v_angle);
			if (DotProduct(To.Normalize(), gpGlobals->v_forward) >= 0.8f)
				Before = pEnt->entindex();
		}
		// H9: where Apollo RP runs its VGUI plaque names the NPC and says the key (ARP_Core, H9_IsStoryNpc: noise1 ms_talk), and a game
		// without H9's panels gets ARP's own centre line, so nothing is said here; elsewhere H9's banner, the centre line only for a game without it
		if (Before && Before != s_Player[idx].Hinted && !ArpPlaque())
		{
			const char *pszName = MSHost_Entity(Before)->DisplayName();
			if (!MSNote_Banner(pPlayer->edict(), "ms.talk", UTIL_VarArgs("%s\nPress use (default e) to talk", pszName), 0xE6E6E6, 2.5f, 620))
				CLIENT_PRINTF(pPlayer->edict(), print_center, UTIL_VarArgs("%s\n(use key)\n", pszName));
		}
		// H9: the centre line it said to every game
		// if (Before && Before != s_Player[idx].Hinted)
		//	CLIENT_PRINTF(pPlayer->edict(), print_center, UTIL_VarArgs("%s\n(use key)\n", MSHost_Entity(Before)->DisplayName()));
		s_Player[idx].Hinted = Before;
	}
}

static void Rows()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = QuestPlayer(idx);
		if (!pPlayer || (pPlayer->m_CharacterState != CHARSTATE_LOADED && s_Player[idx].Rows.empty()))
			continue;
		std::string Now = MSBook_Rows(pPlayer), Who = MSChar_Id(pPlayer);
		if (Now == s_Player[idx].Rows && (Now.empty() || Who == s_Player[idx].Who))
			continue;
		s_Player[idx].Rows = Now;
		s_Player[idx].Who = Who;
		MSStrike_ListTo(pPlayer->edict());
	}
}

// msscript_stories has changed. The open conversations end by themselves once their NPC is gone
static void Switch(bool On)
{
	std::swap(g_MSBook, s_Aside);
	for (size_t i = 0; i < s_Standing.size(); i++)
		if (CBaseEntity *pEnt = s_Standing[i].NPC)
		{
			UTIL_Remove(pEnt);
			s_Standing[i].NPC = NULL;
		}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		bool Shown = !s_Player[idx].Rows.empty();
		s_Player[idx] = quester_t();
		if (CBasePlayer *pPlayer = Shown ? QuestPlayer(idx) : NULL)
			MSStrike_ListTo(pPlayer->edict());
	}
	s_NextNPC = s_NextRows = s_NextHint = 0;
	SERVER_PRINT(On ? "msscript: the stories are on\n" : "msscript: the stories are off\n");
}

void MSQuests_Think()
{
	MSTalk_Think();
	if (g_MSBook.Stories.empty() && s_Aside.Stories.empty())
		return;
	bool On = CVAR_GET_FLOAT(s_On.name) != 0;
	if (On == g_MSBook.Stories.empty())
		Switch(On);
	if (!On)
		return;
	MSBook_Think();
	if (gpGlobals->time >= s_NextNPC)
	{
		s_NextNPC = gpGlobals->time + NPC_EVERY;
		Stand();
	}
	if (gpGlobals->time >= s_NextHint)
	{
		s_NextHint = gpGlobals->time + HINT_EVERY;
		Hints();
	}
	if (gpGlobals->time >= s_NextRows)
	{
		s_NextRows = gpGlobals->time + ROWS_EVERY;
		Rows();
	}
}

// strike.cpp, as it sends the panel's list: the map's objectives, then the player's own quests
const char *MSQuests_List(edict_t *pEdict, const char *pszObjectives)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 1 || idx > MAXPLAYERS || s_Player[idx].Rows.empty())
		return pszObjectives;
	static std::string s_List;
	s_List = pszObjectives;
	if (!s_List.empty() && s_List[s_List.size() - 1] != '\n')
		s_List += '\n';
	// whole rows only
	const std::string &Rows = s_Player[idx].Rows;
	for (size_t At = 0; At < Rows.size();)
	{
		size_t End = Rows.find('\n', At);
		if (End == std::string::npos)
			break;
		if (s_List.size() + End + 1 - At > LIST_MOST)
			break;
		s_List += Rows.substr(At, End + 1 - At);
		At = End + 1;
	}
	if (!s_List.empty() && s_List[s_List.size() - 1] == '\n')
		s_List.erase(s_List.size() - 1);
	return s_List.c_str();
}

void MSQuests_News(CBasePlayer *pPlayer, int Kind, const char *pszText, int Have, int Need)
{
	edict_t *pEdict = pPlayer->edict();
	std::string Text = pszText;
	s_NextRows = 0; // the panel follows at once
	if (Kind != MSBOOK_NEWS_FAILED && MSStrike_PopupTo(pEdict, Kind, pszText, Have, Need))
		return;
	if (Kind == MSBOOK_NEWS_DONE)
		Text = "Done: " + Text;
	else if (Kind == MSBOOK_NEWS_FAILED)
		Text = "Failed: " + Text;
	else if (Need > 0)
		Text += " (" + std::to_string(Have) + "/" + std::to_string(Need) + ")";
	MSEventLog_Notice(pEdict, MSLOG_OBJECTIVE, Text.c_str());
}

// /quests, ms_quests. False: not this command
bool MSQuests_Command(edict_t *pEdict)
{
	bool Say = !stricmp(CMD_ARGV(0), "say") || !stricmp(CMD_ARGV(0), "say_team");
	const char *pszWhat = Say ? CMD_ARGV(1) : CMD_ARGV(0);
	if (Say ? (stricmp(pszWhat, "/quests") && stricmp(pszWhat, "!quests")) : stricmp(pszWhat, "ms_quests"))
		return false;
	CBasePlayer *pPlayer = QuestPlayer(ENTINDEX(pEdict));
	if (!pPlayer || !MSHost_Adventure())
		return false;
	std::string Rows = MSBook_Rows(pPlayer), Text;
	for (size_t i = 0; i < Rows.size();)
	{
		size_t End = Rows.find('\n', i);
		std::string Row = Rows.substr(i + 1, End - i - 1);
		Text += (Rows[i] == 'C' ? " (" + Row + ")" : (Text.empty() ? "" : "\n") + Row);
		i = End + 1;
	}
	if (Text.empty())
		Text = "You are on no quest.";
	CLIENT_PRINTF(pEdict, print_console, (Text + "\n").c_str());
	for (size_t i = 0; i < Text.size();)
	{
		size_t End = Text.find('\n', i);
		if (End == std::string::npos)
			End = Text.size();
		MSEventLog_Notice(pEdict, MSLOG_OBJECTIVE, Text.substr(i, End - i).c_str());
		i = End + 1;
	}
	return true;
}

// For tests with bots as the players, who have no game to type in: the command's words from the fourth on, as if typed by him
static const char *(*s_pfnArgv)(int);
static int (*s_pfnArgc)(void);
static const char *TypedArgv(int i) { return s_pfnArgv(i + 3); }
static int TypedArgc() { return s_pfnArgc() - 3; }
static void Typed(edict_t *pEdict)
{
	s_pfnArgv = g_engfuncs.pfnCmd_Argv;
	s_pfnArgc = g_engfuncs.pfnCmd_Argc;
	g_engfuncs.pfnCmd_Argv = TypedArgv;
	g_engfuncs.pfnCmd_Argc = TypedArgc;
	if (!MSDialog_Command(pEdict))
		MSQuests_Command(pEdict);
	g_engfuncs.pfnCmd_Argv = s_pfnArgv;
	g_engfuncs.pfnCmd_Argc = s_pfnArgc;
}

static void Cmd_Story()
{
	std::string Do = CMD_ARGC() > 1 ? CMD_ARGV(1) : "", Quest = CMD_ARGC() > 3 ? CMD_ARGV(3) : "";
	if (Do.empty())
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_story: %d stories (msscript_stories %g), %d quests, %d NPCs on %s\n", (int)g_MSBook.Stories.size(), CVAR_GET_FLOAT(s_On.name), (int)g_MSBook.Quests.size(),
			g_MSBook.Stories.empty() ? 0 : (int)s_Here.size(), STRING(gpGlobals->mapname)));
		for (size_t i = 0; i < g_MSBook.Quests.size(); i++)
			SERVER_PRINT(("  quest " + g_MSBook.Quests[i].Id + " \"" + g_MSBook.Quests[i].Title + "\", " + std::to_string(g_MSBook.Quests[i].Steps.size()) + " steps\n").c_str());
		for (size_t i = 0; i < s_Here.size() && g_MSBook.Stories.size(); i++)
		{
			CBaseEntity *pEnt = s_Standing[i].NPC;
			Vector At = pEnt ? pEnt->pev->origin : g_vecZero;
			SERVER_PRINT(UTIL_VarArgs("  npc %s entity %d at %.0f %.0f %.0f\n", g_MSBook.Spots[s_Here[i]].NPC.c_str(), pEnt ? pEnt->entindex() : 0, At.x, At.y, At.z));
		}
		return;
	}
	CBasePlayer *pPlayer = CMD_ARGC() > 2 ? QuestPlayer(atoi(CMD_ARGV(2))) : NULL;
	if (!pPlayer)
	{
		SERVER_PRINT("usage: msscript_story [here|talk|quests <player index> | start|finish|fail|forget <player index> <story.quest>]\n");
		return;
	}
	if (Do == "here")
	{
		Vector Feet = pPlayer->pev->origin + Vector(0, 0, pPlayer->pev->mins.z);
		SERVER_PRINT(UTIL_VarArgs("msscript_story: map %s at %.0f %.0f %.0f yaw %.0f\n", STRING(gpGlobals->mapname), Feet.x, Feet.y, Feet.z, pPlayer->pev->v_angle.y));
		return;
	}
	if (Do == "use" && MSProbe_Bots()) // for tests with bots as the players: he looks at that entity and presses the use key
	{
		CBaseEntity *pAt = atoi(Quest.c_str()) > gpGlobals->maxClients && atoi(Quest.c_str()) < gpGlobals->maxEntities ? MSHost_Entity(atoi(Quest.c_str())) : NULL;
		if (!pAt)
			return;
		Vector Eyes = pPlayer->pev->origin + pPlayer->pev->view_ofs;
		gpGlobals->v_forward = (pAt->Center() - Eyes).Normalize();
		MSChests_Use(pPlayer, Eyes);
		return;
	}
	if (Do == "type" && MSProbe_Bots())
	{
		Typed(pPlayer->edict());
		return;
	}
	if (Do == "talk")
	{
		const mstalkpage_t *pPage = MSTalk_Page(pPlayer);
		SERVER_PRINT(pPage ? ("msscript_story: " + pPage->Name + ": " + pPage->Line + "\n").c_str() : "msscript_story: he talks to nobody\n");
		for (size_t i = 0; pPage && i < pPage->Answers.size(); i++)
			SERVER_PRINT(("  " + std::to_string(i + 1) + ". " + pPage->Answers[i].Text + "\n").c_str());
		if (pPage)
			SERVER_PRINT(("  (page " + std::to_string(pPage->Serial) + ")\n").c_str());
		return;
	}
	if (Do == "quests")
	{
		static const char *const States[] = {"none", "active", "reward", "done", "failed"};
		for (size_t i = 0; i < g_MSBook.Quests.size(); i++)
		{
			msbookquest_t &Q = g_MSBook.Quests[i];
			msbookrecord_t R = MSBook_Record(pPlayer, Q.Id.c_str());
			int Have = 0, Need = 0;
			if (R.State == MSBOOK_ACTIVE)
				MSBook_Count(pPlayer, Q, R, Have, Need);
			SERVER_PRINT(UTIL_VarArgs("msscript_story: %s %s step %s %d/%d finished %d\n", Q.Id.c_str(), States[R.State], R.State == MSBOOK_ACTIVE ? Q.Steps[MSBook_StepIndex(Q, R)].Id.c_str() : "-", Have, Need, R.Times));
		}
		return;
	}
	msdealpart_t Part;
	Part.What = msdealpart_t::QUEST;
	Part.Do = Do;
	Part.Name = Quest;
	Part.Count = 1;
	std::string Why;
	bool Done = false;
	if (!MSBook_Quest(Quest.c_str()))
		Why = "there is no such quest";
	else if (Do == "forget")
	{
		for (int i = 0; i < pPlayer->m_Quests.size(); i++)
			if (pPlayer->m_Quests[i].Name == ("h9q_" + Quest).c_str())
			{
				pPlayer->m_Quests.erase(i--);
				Done = true;
			}
		MSTalk_Save(pPlayer);
	}
	else if (Do == "start" || Do == "finish" || Do == "fail")
		Done = MSTalk_Deal(NULL, pPlayer, std::vector<msdealpart_t>(1, Part), Why);
	SERVER_PRINT(("msscript_story: " + Do + " " + Quest + (Done ? ": done\n" : ": not done. " + Why + "\n")).c_str());
}

void MSQuests_Register()
{
	CVAR_REGISTER(&s_On);
	REG_SVR_COMMAND("msscript_story", Cmd_Story);
}
