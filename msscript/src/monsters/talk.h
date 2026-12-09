// msscript: conversations with NPCs, ours. An NPC's script gives the pages: an event that says the NPC's line (talk.say) and
// registers the answers (Classic's reg.mitem.* and menuitem.register). Classic's menus (menu.autoopen, menu.open,
// game_menu_getoptions) are the same thing with no line. One conversation a player; any number of players with one NPC.
//
// The commands an NPC's script has (docs: tools/dialog_maker/README.txt):
//   talk.say <text>                     the line of this page; more than one are joined
//   talk.sound <file>                   a recorded sound of this page's line, below sound/. The story's file names it too
//                                       (storybook.h); without the file the line is spoken live
//   talk.goto <player> <event>          the page that comes next, once this event is over
//   talk.end <player>                   the conversation is over
//   talk.take <player> credits <n> | item <item> <n>
//   talk.give <player> credits <n> | item <item> <n> | xp <skill|best> <n>
//   talk.quest <player> start|advance|finish|fail <quest>
//   talk.note <player> set|unset <name>
//   talk.deal <player> [event]          all the talk.take, give, quest and note lines before it at once, or none of them:
//                                       then <event> is the next page and the rest of this event does not run
//   talk.used <player>                 the player used this thing: every running step that asks for it is done
//   talk.store <player> <store> <wait> <event> <item:n;item:n>
//                                       a chest of the character's own (H9's search window), filled again after <wait>
//                                       seconds of real time; <event> is the next page while there is nothing in it
// and $talk(<player>,<question>[,<name>]) answers a question about the player (MSTalk_Ask).
//
// The server decides: an answer counts only when it was offered on the page the player has open, the player is still at the
// NPC, and the page, asked again, still offers it. Host-free: the harness and the plugin share it.
#pragma once
// Classic's stackstring.h makes "vector" another word for its own list: the standard one is read and used without it, and
// whoever includes this keeps Classic's. mswords_t is for them
#include <string>
#pragma push_macro("vector")
#undef vector
#include <vector>
typedef std::vector<std::string> mswords_t;

class CMSMonster;
class CBasePlayer;

#define MSTALK_ANSWERS 9   // answers a page shows: the keys 1 to 9
#define MSTALK_TEXT 480	   // characters of a page's line
#define MSTALK_REACH 160.0f // units between the player and the NPC's box beyond which the conversation ends

struct mstalkanswer_t
{
	std::string Text;
	bool Open; // false: shown, and cannot be given
};
struct mstalkpage_t
{
	std::string Name, Line; // the NPC's name and what it says
	std::string Sound;		// a recorded sound of it, "" for none
	std::vector<mstalkanswer_t> Answers;
	int Serial; // counted up with each page a player is shown
};

// What the host does for it. A NULL member: nothing, or the answer "no"
struct mstalkhost_t
{
	void (*Show)(CMSMonster *pNPC, CBasePlayer *pPlayer, const mstalkpage_t &Page);
	void (*Close)(CBasePlayer *pPlayer);
	void (*Tell)(CBasePlayer *pPlayer, const char *pszText); // a short line: why something could not be done, what was paid
	void (*QuestNews)(CBasePlayer *pPlayer, int Kind, const char *pszText, int Have, int Need); // Kind: MSBOOK_NEWS_* (storybook.h)
	void (*Saved)(CBasePlayer *pPlayer); // items or credits changed hands: the host's own inventory is written too
	// Apollo RP's: "job", "team" or "faction" with a name: 1 or 0. "count" and "take" with an item's name: how many
	int (*Arp)(CBasePlayer *pPlayer, const char *pszWhat, const char *pszName, int Count);
};
extern mstalkhost_t g_MSTalkHost;

// From the NPC's own code (msmonsterserver.cpp, npcscript.cpp)
void MSTalk_Open(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszEvent);
bool MSTalk_IsCommand(const char *pszName);
void MSTalk_AddCommands(void (*Add)(const char *pszName));
// A talk.* command. False: the rest of the event does not run
bool MSTalk_Command(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszName, const mswords_t &Params);
bool MSTalk_Payment(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszPayment, bool Silent); // Classic's "gold:50;item:2"
bool MSTalk_Ask(CMSMonster *pNPC, CBasePlayer *pPlayer, const char *pszWhat, const char *pszName, std::string &Answer);

// From the host
bool MSTalk_Answer(CBasePlayer *pPlayer, int Serial, int Answer); // Answer: 0 and up, on the page with that serial
void MSTalk_Leave(CBasePlayer *pPlayer);						   // the player closed the window
void MSTalk_Left(int idx);										   // the player is gone
CMSMonster *MSTalk_With(CBasePlayer *pPlayer);					   // NULL: with nobody
const mstalkpage_t *MSTalk_Page(CBasePlayer *pPlayer);			   // the page the player has open, NULL: none
mswords_t MSTalk_LogLines(const mstalkpage_t &Page, size_t Most); // "Name: line", split at spaces into rows of so many characters
void MSTalk_Think();											   // often: conversations somebody walked away from end
void MSTalk_Reset();											   // the map's start and end

// A deal: all of its parts, or none. Nothing is made twice: what the character remembers is written before goods change hands
struct msdealpart_t
{
	enum what_e
	{
		TAKE_CREDITS,
		TAKE_ITEM,
		GIVE_CREDITS,
		GIVE_ITEM,
		GIVE_XP,	// Name: the skill, or "best"
		QUEST,		// Name: the quest, Do: start, advance, finish, fail; used and paid are the book's own
		NOTE		// Name: the note, Count: 1 set, 0 not
	} What;
	std::string Name, Do;
	int Count;
};
bool MSTalk_Deal(CMSMonster *pNPC, CBasePlayer *pPlayer, const std::vector<msdealpart_t> &Parts, std::string &Why);
int MSTalk_ItemCount(CBasePlayer *pPlayer, const char *pszItem); // carried and not equipped
std::string MSTalk_ItemName(const char *pszItem);
int MSTalk_SkillByName(CBasePlayer *pPlayer, const char *pszName); // "best": the highest one; -1: none
void MSTalk_Save(CBasePlayer *pPlayer);
#pragma pop_macro("vector")
