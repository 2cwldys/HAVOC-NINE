// msscript: conversations in the game. What an NPC says and the answers are put together by src/monsters/talk.cpp; here they are
// shown and answered:
//  - H9's window (ms.talk): the NPC's name, its line broken into rows, the answers on the keys 1 to 9. ESC leaves. It stays
//    passive: the player can walk and look, and walking away ends it
//  - a game without H9 VGUI reads it in the console and answers with ms_answer <n>
//  - the line also stands in the event log of who is spoken to, whether or not it is heard
//  - a line with a recorded sound (talk.sound) that the server has: that is played from the NPC. Any other line is spoken live
//    by the players' own games (h9_tts.amxx: h9_tts_say; its switch is h9_tts_npcs). The voice is the
//    script's constant TALK_VOICE (man, woman, mech, bot, droid, msr_man, msr_woman, with :variant:depth if wanted), else one
//    from the NPC's gender and name
// An answer's control number says which of the last pages it belongs to, so that a key pressed as the page changes is not
// taken for an answer to the new one.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/character.h"
#include "../character/inventory.h"
#include "../monsters/storybook.h"
#undef vector
#include "eventlog.h"
#include "gearshare.h"
#include "h9vgui.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
void MSSheet_Close(CBasePlayer *pPlayer); // statsheet.cpp: it stands where this window does
void MSQuests_News(CBasePlayer *pPlayer, int Kind, const char *pszText, int Have, int Need); // quests.cpp

#define TALK_ID "ms.talk"
#define TALK_W 360 // units of a 480 high screen
#define TALK_IN 330 // inside the frame
#define TALK_ROW 12
#define TALK_ANSWER 14
#define TALK_ROWS 9			   // of the NPC's line
#define TALK_EM 9.9f		   // the widest the detail font gets, its em in units (a 1280 x 720 screen)
#define TALK_PER_SECOND 6	   // answers read from one player
#define TALK_LOG 180		   // characters of a line of the event log (eventlog.cpp)

enum
{
	C_NAME = 1,
	C_LINE = 2,							  // TALK_ROWS of them
	C_ANSWER = C_LINE + TALK_ROWS,		  // BANKS times ten: the page's serial says which ten
	BANKS = 3,
};

struct window_t
{
	float CmdTime;
	int CmdCount;
};
static window_t s_Window[MAXPLAYERS + 1];

static CBasePlayer *TalkPlayer(edict_t *pEdict)
{
	int idx = pEdict ? ENTINDEX(pEdict) : 0;
	CBaseEntity *pEnt = idx >= 1 && idx <= MAXPLAYERS && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	return pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
}

// Arial's widths, thousandths of its em, from the space on
static const short s_Wide[95] = {278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556, 556, 556, 278, 278, 584, 584, 584, 556,
	1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778, 667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556,
	333, 556, 556, 500, 556, 556, 278, 556, 556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584};
static float Wide(char c) { return ((unsigned char)c >= 32 && (unsigned char)c < 127 ? s_Wide[c - 32] : 556) * TALK_EM / 1000; }

// The line as rows that fit, broken at spaces. tools/dialog_maker/dm/fit.py counts the same way
static std::vector<std::string> Rows(const std::string &Text, float Width, size_t Most)
{
	std::vector<std::string> Out;
	std::string Row;
	float At = 0;
	for (size_t i = 0; i <= Text.size();)
	{
		size_t End = Text.find(' ', i);
		if (End == std::string::npos)
			End = Text.size();
		std::string Word = Text.substr(i, End - i);
		float W = 0;
		for (size_t c = 0; c < Word.size(); c++)
			W += Wide(Word[c]);
		if (!Row.empty() && (At + Wide(' ') + W > Width || Row.size() + 1 + Word.size() > 126))
		{
			Out.push_back(Row);
			Row = "";
			At = 0;
		}
		if (!Row.empty())
			Row += ' ', At += Wide(' ');
		Row += Word.substr(0, 126);
		At += W;
		i = End + 1;
	}
	if (!Row.empty())
		Out.push_back(Row);
	if (Out.size() > Most)
	{
		Out.resize(Most);
		Out.back() += " ...";
	}
	return Out;
}

// The recorded sounds of this map's NPCs, as precached. One whose file is not there is left out: its line is spoken live
static std::vector<std::string> s_Sounds;
void MSDialog_Precache(const char *pszSound)
{
	if (std::find(s_Sounds.begin(), s_Sounds.end(), pszSound) != s_Sounds.end())
		return;
	int Length = 0;
	byte *pData = LOAD_FILE_FOR_ME((char *)(std::string("sound/") + pszSound).c_str(), &Length);
	if (!pData)
	{
		SERVER_PRINT((std::string("msscript: there is no sound/") + pszSound + ": its line is spoken live\n").c_str());
		return;
	}
	FREE_FILE(pData);
	PRECACHE_SOUND((char *)STRING(ALLOC_STRING(pszSound)));
	s_Sounds.push_back(pszSound);
}
static bool Recorded(CMSMonster *pNPC, const std::string &Sound)
{
	if (Sound.empty() || std::find(s_Sounds.begin(), s_Sounds.end(), Sound) == s_Sounds.end())
		return false;
	EMIT_SOUND_DYN2(pNPC->edict(), CHAN_VOICE, Sound.c_str(), 1.0f, ATTN_NORM, 0, PITCH_NORM);
	return true;
}

static void Speak(CMSMonster *pNPC, const char *pszText)
{
	if (CVAR_GET_FLOAT("h9_tts_npcs") <= 0)
		return;
	std::string Text;
	bool Word = false;
	for (const char *p = pszText; *p; p++)
	{
		char c = (unsigned char)*p <= ' ' || *p == '"' || *p == '%' ? ' ' : *p; // the console reads a ", the message a %
		Word |= isalnum((unsigned char)c) != 0;
		Text += c;
	}
	if (!Word)
		return;
	std::string Voice = pNPC->GetFirstScriptVar("TALK_VOICE");
	bool Good = Voice != "TALK_VOICE" && !Voice.empty();
	for (size_t i = 0; i < Voice.size(); i++)
		Good &= isalnum((unsigned char)Voice[i]) || Voice[i] == '_' || Voice[i] == ':' || Voice[i] == '-';
	if (!Good)
	{
		unsigned int Sum = 7; // a voice of its own, the same each time, from its name
		for (const char *p = pNPC->DisplayName(); *p; p++)
			Sum = Sum * 31 + (unsigned char)*p;
		Voice = UTIL_VarArgs("%s:%u:%d", pNPC->m_Gender == GENDER_FEMALE ? "woman" : "man", 1 + Sum / 8 % 12, (int)(Sum / 512 % 5) - 2);
	}
	// a page in place of what the NPC is still saying: the player has clicked on, so the new words come at once (h9_tts_replace)
	std::string Line = std::string(UTIL_VarArgs("h9_tts_replace %d ", pNPC->entindex())) + Voice.substr(0, 20) + " \"" + Text + "\"\n";
	SERVER_COMMAND((char *)Line.c_str());
}

static void Show(CMSMonster *pNPC, CBasePlayer *pPlayer, const mstalkpage_t &Page)
{
	edict_t *pEdict = pPlayer->edict();
	if (!Recorded(pNPC, Page.Sound))
		Speak(pNPC, Page.Line.c_str());
	mswords_t Log = MSTalk_LogLines(Page, TALK_LOG);
	for (size_t i = 0; i < Log.size(); i++)
		if (MSNote_Quiet(pEdict)) // H9: the talk window shows the words: the console keeps them
			CLIENT_PRINTF(pEdict, print_console, (Log[i] + "\n").c_str());
		else
			MSEventLog_Send(pEdict, MSLOG_BLUE, Log[i].c_str());
	if (FBitSet(pEdict->v.flags, FL_FAKECLIENT) && !MSSheet_Supported(pEdict))
		return;
	if (!MSSheet_Supported(pEdict))
	{
		CLIENT_PRINTF(pEdict, print_console, ("\n" + Page.Name + ": " + Page.Line + "\n").c_str());
		for (size_t i = 0; i < Page.Answers.size(); i++)
			if (Page.Answers[i].Open)
				CLIENT_PRINTF(pEdict, print_console, (std::string("  ms_answer ") + std::to_string(i + 1) + "   " + Page.Answers[i].Text + "\n").c_str());
		CLIENT_PRINTF(pEdict, print_center, (Page.Name + ": " + Page.Line.substr(0, 150) + (Page.Answers.empty() ? "\n" : "\n(answer in the console)\n")).c_str());
		return;
	}
	MSSheet_Close(pPlayer);
	std::vector<std::string> Line = Rows(Page.Line, TALK_IN, TALK_ROWS);
	bool Any = false;
	for (size_t i = 0; i < Page.Answers.size(); i++)
		Any |= Page.Answers[i].Open;
	int Buttons = (int)Page.Answers.size() + (Any ? 0 : 1);
	int Height = 30 + 18 + (int)Line.size() * TALK_ROW + 6 + Buttons * TALK_ANSWER; // the frame, the name, the rest
	MSVgui_Begin(pEdict, H9V_OP_PANEL, TALK_ID);
	WRITE_BYTE(0); // passive; closed by a death
	WRITE_BYTE(H9V_L);
	WRITE_SHORT(0);
	WRITE_SHORT(0);
	WRITE_SHORT(TALK_W);
	WRITE_SHORT(Height);
	WRITE_STRING("#panel");
	WRITE_BYTE(0);
	MESSAGE_END();
	MSVgui_Ctrl(pEdict, TALK_ID, C_NAME, H9V_LABEL, 0, 0, TALK_IN, 14, H9V_FONT_TITLE, 0, 0, Page.Name.substr(0, 60).c_str(), false, 0);
	int y = 18;
	for (size_t r = 0; r < Line.size(); r++, y += TALK_ROW)
		MSVgui_Ctrl(pEdict, TALK_ID, C_LINE + r, H9V_LABEL, 0, y, TALK_IN, TALK_ROW, H9V_FONT_DETAIL, 0, 0, Line[r].c_str(), false, 0);
	y += 6;
	int Bank = C_ANSWER + Page.Serial % BANKS * 10;
	for (size_t i = 0; i < Page.Answers.size(); i++, y += TALK_ANSWER)
	{
		// The game writes a key's number before the text
		const mstalkanswer_t &A = Page.Answers[i];
		MSVgui_Ctrl(pEdict, TALK_ID, Bank + i, A.Open ? H9V_BUTTON : H9V_LABEL, 0, y, TALK_IN, TALK_ANSWER - 2, H9V_FONT_DETAIL, 1, A.Open ? i + 1 : 0, A.Text.substr(0, 120).c_str(), false,
			A.Open ? 0 : (int)0xFF808890);
	}
	if (!Any)
		MSVgui_Ctrl(pEdict, TALK_ID, Bank + 9, H9V_BUTTON, 0, y, TALK_IN, TALK_ANSWER - 2, H9V_FONT_DETAIL, 1, 1, "Close", false, 0);
	MSVgui_Begin(pEdict, H9V_OP_COMMIT, TALK_ID);
	MESSAGE_END();
}
static void Closed(CBasePlayer *pPlayer)
{
	if (!MSSheet_Supported(pPlayer->edict()))
		return;
	MSVgui_Begin(pPlayer->edict(), H9V_OP_CLOSE, TALK_ID);
	MESSAGE_END();
}
static void Tell(CBasePlayer *pPlayer, const char *pszText) { MSEventLog_Notice(pPlayer->edict(), MSLOG_NORMAL, pszText); }
static void Saved(CBasePlayer *pPlayer)
{
	if (pPlayer->m_GearLinked)
		MSGear_Ask(UTIL_VarArgs("arp_h9_gear_save %d", pPlayer->entindex()));
}

// Apollo RP's answers are ARP_H9Stories' (arp_h9_story_ask, the answer in arp_h9_story_got). No plugin, or arp_h9_stories 0: no
static int ArpAsk(CBasePlayer *pPlayer, const char *pszWhat, const char *pszName, int Count)
{
	if (CVAR_GET_FLOAT("arp_h9_stories") <= 0)
		return 0;
	std::string Name;
	for (const char *p = pszName; *p && Name.size() < 48; p++)
		if ((unsigned char)*p >= 32 && *p != '"')
			Name += *p;
	CVAR_SET_STRING("arp_h9_story_got", "0");
	SERVER_COMMAND((char *)(std::string(UTIL_VarArgs("arp_h9_story_ask %d %s %d \"", pPlayer->entindex(), pszWhat, Count)) + Name + "\"\n").c_str());
	SERVER_EXECUTE();
	return (int)CVAR_GET_FLOAT("arp_h9_story_got");
}

// h9vgui ms.talk <control> <value>, and ms_answer <n> | bye. False: not for this window
bool MSDialog_Command(edict_t *pEdict)
{
	bool Window = !stricmp(CMD_ARGV(0), "h9vgui") && !stricmp(CMD_ARGV(1), TALK_ID);
	if (!Window && stricmp(CMD_ARGV(0), "ms_answer"))
		return false;
	CBasePlayer *pPlayer = TalkPlayer(pEdict);
	if (!pPlayer)
		return true;
	window_t &Win = s_Window[pPlayer->entindex()];
	if (gpGlobals->time - Win.CmdTime >= 1.0f || gpGlobals->time < Win.CmdTime)
		Win.CmdTime = gpGlobals->time, Win.CmdCount = 0;
	if (++Win.CmdCount > TALK_PER_SECOND)
		return true;
	const mstalkpage_t *pPage = MSTalk_Page(pPlayer);
	if (!pPage)
		return true;
	if (!Window)
	{
		if (!stricmp(CMD_ARGV(1), "bye"))
			MSTalk_Leave(pPlayer);
		else
			MSTalk_Answer(pPlayer, pPage->Serial, atoi(CMD_ARGV(1)) - 1);
		return true;
	}
	int Ctl = atoi(CMD_ARGV(2)), Bank = C_ANSWER + pPage->Serial % BANKS * 10;
	if (Ctl == 0 && !stricmp(CMD_ARGV(3), "close"))
		MSTalk_Leave(pPlayer);
	else if (Ctl == Bank + 9)
		MSTalk_Leave(pPlayer);
	else if (Ctl >= Bank && Ctl < Bank + MSTALK_ANSWERS)
		MSTalk_Answer(pPlayer, pPage->Serial, Ctl - Bank);
	return true;
}

void MSDialog_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	MSTalk_Left(idx);
	memset(&s_Window[idx], 0, sizeof(window_t));
}
void MSDialog_MapStart()
{
	MSTalk_Reset();
	s_Sounds.clear();
	memset(s_Window, 0, sizeof(s_Window));
}
void MSDialog_Register()
{
	mstalkhost_t Host = {Show, Closed, Tell, MSQuests_News, Saved, ArpAsk};
	g_MSTalkHost = Host;
}
