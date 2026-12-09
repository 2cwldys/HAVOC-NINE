// msscript: stories, ours. A story is a file of msscript/stories/ that says which NPCs stand where, the places and the
// quests; its NPCs' scripts are msscript/scripts/stories/<story>/<npc>.script (talk.h). msscript/stories.txt names the
// stories a server plays, one a line. tools/dialog_maker writes all of them; they are plain text, for a person too:
//
//   story <id> "<title>"
//   npc <npc> "<name>"                                  its script: stories/<story>/<npc>
//   at <npc> <map> <x> <y> <z> <yaw>                     feet; one line for each place it stands at
//   sound <npc> <file>                                   a recorded sound of one of its lines, below sound/ (talk.sound)
//   place <place> <map> <x> <y> <z> <radius> "<name>"
//   quest <quest> "<title>"                              named <story>.<quest> everywhere else
//   repeat once | always | wait <seconds of real time>
//   step <step> talk <npc> "<text>"
//   step <step> bring <npc> <item> <count> "<text>"      done at the NPC by talk.quest <player> advance: it takes the items
//   step <step> kill <monster script|race:<race>|any> <count> "<text>"
//   step <step> reach <place> "<text>"
//   step <step> use <npc> "<text>"                       done by talk.used <player>, from the thing's script
//   reward credits <n> | item <item> <n> | xp <skill|best> <n>
//
// The last step done: the reward is paid and the quest is over. A reward that does not fit waits until it does.
// What a character has begun and finished is in its own file (m_Quests, names that begin with h9q_): it follows the
// character over deaths, maps and servers of the same character files, and no other character has it. Host-free.
#pragma once
#include "talk.h"
#pragma push_macro("vector")
#undef vector

struct msbookstep_t
{
	enum kind_e
	{
		TALK,
		BRING,
		KILL,
		REACH,
		USE
	} Kind;
	std::string Id;
	std::string What; // the NPC or thing (<story>/<npc>), the place (<story>/<place>), or the monster
	std::string Item; // bring
	int Count;
	std::string Text;
};
struct msbookquest_t
{
	enum repeat_e
	{
		ONCE,
		ALWAYS,
		WAIT
	} Repeat;
	std::string Id, Story, Title;
	int Wait;
	std::vector<msbookstep_t> Steps;
	std::vector<msdealpart_t> Reward;
};
struct msbookplace_t
{
	std::string Id, Name, Map;
	Vector Origin;
	float Radius;
};
struct msbooknpc_t
{
	std::string Id, Name, Script; // <story>/<npc>, its name, stories/<story>/<npc>
};
struct msbookspot_t
{
	std::string NPC, Script, Map;
	Vector Origin;
	float Yaw;
};
struct msbooksound_t
{
	std::string NPC, File;
};
struct msstorybook_t
{
	std::vector<std::string> Stories;
	std::vector<msbookquest_t> Quests;
	std::vector<msbookplace_t> Places;
	std::vector<msbooknpc_t> NPCs;
	std::vector<msbookspot_t> Spots;
	std::vector<msbooksound_t> Sounds;
};
extern msstorybook_t g_MSBook;

// Reads msscript/stories.txt and every story it names. Problems goes to the console, a line each; a story with one is left out
void MSBook_Load(void (*Problem)(const char *pszText));
bool MSBook_Parse(const char *pszStory, const char *pszText, std::string &Why); // one story's file, added to g_MSBook
void MSBook_Clear();

enum msbookstate_e
{
	MSBOOK_NONE, // never begun
	MSBOOK_ACTIVE,
	MSBOOK_REWARD, // every step done, the reward waits until there is room for it
	MSBOOK_DONE,
	MSBOOK_FAILED
};
struct msbookrecord_t
{
	msbookstate_e State;
	std::string Step; // the running step
	int Count;		  // of it
	long Time;		  // when it was begun, finished or failed, the real clock
	int Times;		  // finished
};
msbookquest_t *MSBook_Quest(const char *pszId);
msbookrecord_t MSBook_Record(CBasePlayer *pPlayer, const char *pszQuest);
int MSBook_StepIndex(const msbookquest_t &Quest, const msbookrecord_t &Record); // the first one when the story no longer has the step
bool MSBook_CanStart(CBasePlayer *pPlayer, const char *pszQuest);
bool MSBook_Ready(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszQuest); // advance would do the running step here and now
bool MSBook_Note(CBasePlayer *pPlayer, const char *pszName);

// The parts of a deal that are about quests (talk.cpp). Check: whether it can be done, and what it takes besides
bool MSBook_Check(CMSMonster *pNPC, CBasePlayer *pPlayer, const msdealpart_t &Part, std::vector<msdealpart_t> &Takes, std::string &Why);
void MSBook_Apply(CMSMonster *pNPC, CBasePlayer *pPlayer, const msdealpart_t &Part);
void MSBook_Commit(CBasePlayer *pPlayer, bool Quiet = false); // it is done: the player is told, and paid what is due. Quiet: no word when that does not fit
void MSBook_Discard();					  // it is not: nobody is told

// What happens in the world
void MSBook_Killed(CMSMonster *pMonster, entvars_t *pevAttacker); // counts for everybody who hurt it
void MSBook_Used(CMSMonster *pThing, CBasePlayer *pPlayer);
void MSBook_Think(); // a few times a second: places reached, rewards that wait, the news to tell

enum
{
	MSBOOK_NEWS_NEW = 1, // as the objective panel's pop-ups
	MSBOOK_NEWS_STEP,
	MSBOOK_NEWS_DONE,
	MSBOOK_NEWS_FAILED
};
// The running quests as rows of the objective panel: "O<text>", then "C<have>/<need>" when it counts, each ended by a newline
std::string MSBook_Rows(CBasePlayer *pPlayer);
// Of the running step: how many are there, and how many it needs
void MSBook_Count(CBasePlayer *pPlayer, const msbookquest_t &Quest, const msbookrecord_t &Record, int &Have, int &Need);

// Classic's quest set|unset and $get_quest_data on the same list. The names H9 keeps there itself are not a script's
bool MSBook_ScriptData(CBasePlayer *pPlayer, const char *pszName, const char *pszData); // NULL: unset
const char *MSBook_ScriptRead(CBasePlayer *pPlayer, const char *pszName);				// "0": not set
#pragma pop_macro("vector")
