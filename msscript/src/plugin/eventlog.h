// msscript: the event log (eventlog.cpp). A line to a player: on H9's client (userinfo _mslog 1 or more) in the event log at the
// bottom left (the user message MSLog, reTS/cl_dll/ms/eventlog.cpp); on any other game as before, as chat or in the middle of
// the screen.
#pragma once

// The kinds of line, as Classic's hudevent_e (msworld.h) and the client's eventlog_calc.h number them
enum mslogkind_e
{
	MSLOG_NORMAL = 0,
	MSLOG_UNABLE = 1,	 // something the player could not do
	MSLOG_ATTACK = 2,	 // the player's own blows and shots
	MSLOG_ATTACKED = 3,	 // blows on the player
	MSLOG_GOOD = 4,		 // something good
	MSLOG_BLUE = 5,		 // something of note
	MSLOG_OBJECTIVE = 6, // the strike's words: objectives, waves, bosses
};

// Whether this player's game draws the event log
bool MSEventLog_Supported(edict_t *pEdict);
// A line that was chat before: to the log, else as chat (a trailing line break is not needed)
void MSEventLog_Send(edict_t *pEdict, int Kind, const char *pszText);
// A line that was in the middle of the screen before: to the log, else there. Urgent: in the middle of the screen as well
void MSEventLog_Notice(edict_t *pEdict, int Kind, const char *pszText, bool Urgent = false);

// The player's own hits on a monster, summed for each target over a short window so that automatic fire does not flood the
// log. Crit: the hit was critical (hitmath.h)
class CBasePlayer;
class CMSMonster;
void MSHitLog_Hit(CBasePlayer *pPlayer, CMSMonster *pMonster, float Dealt, const char *pszType, bool Crit = false);
void MSHitLog_Miss(CBasePlayer *pPlayer, CMSMonster *pMonster); // no caller now: no hit misses since TS decides the hit
// The sums on this monster told now (before the blow that kills it, so that they come before its death's line)
void MSHitLog_Flush(CMSMonster *pMonster);

// The plugin's calls (plugin.cpp): at the worldspawn, and every frame
void MSEventLog_MapStart();
void MSEventLog_Think();
