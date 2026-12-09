// msscript: what NPCs say outside a conversation (the script command saytext).
//  - The words stand in the event log (eventlog.cpp) of every player within the NPC's range (saytextrange), as chat on a game
//    without the log, whether anybody's voices are on or not.
//  - They are heard. A recorded line plays when the script names one and its file is in the game: "say <word>[<seconds>] ..."
//    (sound/npc/<word>.wav), or a playsound on the voice channel (2) or of a file in npc/ or voices/, in the same event as the
//    saytext, before or after it. Without one, or when a file is missing, each player's own game speaks the words (h9_tts.amxx, the command h9_tts_say; its switch is h9_tts_npcs). Which of
//    the two it is is decided a frame later, once the event has run.
//  - The voice is the script's constant TALK_VOICE (man, woman, mech, bot, droid, msr_man, msr_woman, with :variant:depth if
//    wanted), else one from the NPC's gender and name.
// What players say comes in through plugin.cpp (Heard).
//
//   msscript_log <player index> <kind> <text>     a line in a player's event log, for other plugins (Apollo RP's NPCs); the kinds
//                                                 are eventlog.h's
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "eventlog.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include <map>
#include <string>
#include <vector>

#define SAY_MOST 500 // characters of one saytext
#define LOG_LINE 178 // characters of one line of the log

CBaseEntity *MSHost_Entity(int idx);
extern void (*g_pfnMSSay)(CMSMonster *pMonster, const char *pszEvent, const char *pszText, bool Everyone, float Range); // msmonsterserver.cpp
extern void (*g_pfnMSRecorded)(CBaseEntity *pEntity, const char *pszEvent);											  // host/sounds.cpp
extern bool (*g_pfnMSHasSound)(const char *pszSample);																  // host/sounds.cpp

struct line_t
{
	int Ent, Serial;
	float Time;
	std::string Event, Text;
};
static std::vector<line_t> s_Say, s_Recorded; // this frame's words, and the recorded lines that were started

static std::map<std::string, bool> s_Files;
static bool HasSound(const char *pszSample)
{
	std::map<std::string, bool>::iterator Found = s_Files.find(pszSample);
	if (Found != s_Files.end())
		return Found->second;
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)(std::string("sound/") + pszSample).c_str(), &Size);
	if (pFile)
		FREE_FILE(pFile);
	return s_Files[pszSample] = pFile && Size > 0;
}

static line_t LineOf(CBaseEntity *pEntity, const char *pszEvent, const char *pszText)
{
	line_t L;
	L.Ent = pEntity->entindex();
	L.Serial = pEntity->edict()->serialnumber;
	L.Time = gpGlobals->time;
	L.Event = pszEvent ? pszEvent : "";
	L.Text = pszText;
	return L;
}
static void Recorded(CBaseEntity *pEntity, const char *pszEvent)
{
	if (s_Recorded.size() < 64)
		s_Recorded.push_back(LineOf(pEntity, pszEvent, ""));
}

static void Say(CMSMonster *pMonster, const char *pszEvent, const char *pszText, bool Everyone, float Range)
{
	std::string Text;
	bool Word = false;
	for (const char *p = pszText; *p && Text.size() < SAY_MOST; p++)
	{
		char c = (unsigned char)*p <= ' ' || *p == '"' || *p == '%' ? ' ' : *p; // the console reads a ", the chat a %
		if (c == ' ' && (Text.empty() || Text.back() == ' '))
			continue;
		Word |= isalnum((unsigned char)c) != 0;
		Text += c;
	}
	while (!Text.empty() && Text.back() == ' ')
		Text.pop_back();
	if (!Word)
		return;

	std::string Full = pMonster->DisplayName();
	for (size_t i = 0; i < Full.size(); i++)
		if (Full[i] == '%')
			Full[i] = ' ';
	Full += ": " + Text;
	std::vector<std::string> Lines;
	while (Full.size() > LOG_LINE)
	{
		size_t End = Full.rfind(' ', LOG_LINE);
		if (End == std::string::npos || End < LOG_LINE / 2)
			End = LOG_LINE;
		Lines.push_back(Full.substr(0, End));
		Full = Full.substr(End + (Full[End] == ' '));
	}
	Lines.push_back(Full);
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pPlayer = MSHost_Entity(i);
		if (!pPlayer || !pPlayer->IsPlayer() || (!Everyone && (pPlayer->Center() - pMonster->Center()).Length() > Range))
			continue;
		for (size_t n = 0; n < Lines.size(); n++)
			MSEventLog_Send(pPlayer->edict(), MSLOG_BLUE, Lines[n].c_str());
	}
	ALERT(at_aiconsole, "msscript: %s (#%d) says: %s\n", pMonster->DisplayName(), pMonster->entindex(), Text.c_str());
	if (s_Say.size() < 64)
		s_Say.push_back(LineOf(pMonster, pszEvent, Text.c_str()));
}

static void Speak(CMSMonster *pMonster, const std::string &Text)
{
	std::string Voice = pMonster->GetFirstScriptVar("TALK_VOICE");
	bool Good = Voice != "TALK_VOICE" && !Voice.empty() && Voice.size() <= 20;
	for (size_t i = 0; i < Voice.size(); i++)
		Good &= isalnum((unsigned char)Voice[i]) || Voice[i] == '_' || Voice[i] == ':' || Voice[i] == '-';
	if (!Good)
	{
		unsigned int Sum = 7; // a voice of its own, the same each time, from its name
		for (const char *p = pMonster->DisplayName(); *p; p++)
			Sum = Sum * 31 + (unsigned char)*p;
		Voice = UTIL_VarArgs("%s:%u:%d", pMonster->m_Gender == GENDER_FEMALE ? "woman" : "man", 1 + Sum / 8 % 12, (int)(Sum / 512 % 5) - 2);
	}
	std::string Line = std::string(UTIL_VarArgs("h9_tts_say %d ", pMonster->entindex())) + Voice + " \"" + Text + "\"\n";
	SERVER_COMMAND((char *)Line.c_str());
}

void MSNpcVoice_Think()
{
	if (s_Say.empty() && s_Recorded.empty())
		return;
	bool On = CVAR_GET_FLOAT("h9_tts_npcs") > 0;
	std::vector<line_t> Later;
	for (size_t i = 0; i < s_Say.size(); i++)
	{
		const line_t &L = s_Say[i];
		if (L.Time == gpGlobals->time) // its event may still run
		{
			Later.push_back(L);
			continue;
		}
		bool Plays = false;
		for (size_t r = 0; r < s_Recorded.size(); r++)
			Plays |= s_Recorded[r].Ent == L.Ent && s_Recorded[r].Serial == L.Serial && s_Recorded[r].Time == L.Time && s_Recorded[r].Event == L.Event;
		CBaseEntity *pEnt = MSHost_Entity(L.Ent);
		if (Plays)
			ALERT(at_aiconsole, "msscript: #%d: its recorded line plays\n", L.Ent);
		else if (On && pEnt && pEnt->IsMSMonster() && pEnt->edict()->serialnumber == L.Serial)
			Speak((CMSMonster *)pEnt, L.Text);
	}
	s_Say.swap(Later);
	for (size_t r = s_Recorded.size(); r-- > 0;)
		if (s_Recorded[r].Time != gpGlobals->time)
			s_Recorded.erase(s_Recorded.begin() + r);
}

void MSNpcVoice_MapStart()
{
	s_Say.clear();
	s_Recorded.clear();
	s_Files.clear();
}

static void Cmd_Log()
{
	if (CMD_ARGC() < 4)
	{
		SERVER_PRINT("usage: msscript_log <player index> <kind 0-6> <text>\n");
		return;
	}
	int idx = atoi(CMD_ARGV(1));
	edict_t *pEdict = idx >= 1 && idx <= gpGlobals->maxClients ? INDEXENT(idx) : NULL;
	if (!pEdict || pEdict->free || !pEdict->pvPrivateData || !FBitSet(pEdict->v.flags, FL_CLIENT))
		return;
	std::string Text = std::string(CMD_ARGV(3)).substr(0, 180);
	for (size_t i = 0; i < Text.size(); i++)
		if (Text[i] == '%') // the chat reads it as its own
			Text[i] = ' ';
	MSEventLog_Send(pEdict, atoi(CMD_ARGV(2)), Text.c_str());
}

void MSNpcVoice_Register()
{
	g_pfnMSSay = Say;
	g_pfnMSRecorded = Recorded;
	g_pfnMSHasSound = HasSound;
	REG_SVR_COMMAND("msscript_log", Cmd_Log);
}
