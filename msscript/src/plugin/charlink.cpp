// msscript: a record of Apollo RP for each of the server's own characters (ARP_H9Chars.sma: arp_h9_chars). Apollo RP is told
// which character is in play until it has that one's wallet, items, job and the rest loaded; the gear is joined after that
// (gearshare.cpp). A character that leaves the world takes its record along, and one that owns a ship or leads a faction is
// not deleted. The answers are in cvars of that plugin; where it does not run nothing answers, and every character shares
// the player's one record. Central characters are ARP_H9Central's.
//
// The level and the title of every character in play, central ones too, go to ARP_Core for the plaque others read on the player:
//   arp_h9_level <player> <level> "<title>"     -1: no character in play. Only while its arp_h9_plaque_level is on
//
//   msscript_char <player> [<key>|leave|stay]   for tests, with msscript_probe_bots: the character window's key pressed, and how things stand
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/character.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
bool MSProbe_Bots();
void MSCharWin_Command(edict_t *pEdict, const char *pszKey);
bool MSCharWin_Stay(edict_t *pEdict);

#define CHARLINK_TRY 0.25f

struct charlink_t
{
	void *pBound; // the stand-in this is for
	char Id[12];  // the character asked for
	bool Ready;	  // its record is loaded
	float Next;
};
static charlink_t s_Link[MAXPLAYERS + 1];

static CBasePlayer *LinkPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

// <what> <player> <character>: the answer, -1 when nobody gave one
static int Ask(const char *pszWhat, CBasePlayer *pPlayer, const char *pszId)
{
	char sz[96];
	_snprintf(sz, sizeof(sz) - 1, "%s %d %s\n", pszWhat, pPlayer->entindex(), pszId);
	sz[sizeof(sz) - 1] = 0;
	if (!CVAR_GET_POINTER("arp_h9_char_got")) // the plugin is not on this server
		return -1;
	CVAR_SET_STRING("arp_h9_char_got", "-1");
	SERVER_COMMAND(sz);
	SERVER_EXECUTE();
	return (int)CVAR_GET_FLOAT("arp_h9_char_got");
}

// Whose record it is says nothing here: a bot's, a central character's, one that is never saved
static bool Alone(CBasePlayer *pPlayer)
{
	return !MSHost_CharacterID(pPlayer).len() || MSChar_Central(pPlayer) || !*MSChar_Id(pPlayer);
}

bool MSCharLink_Ready(CBasePlayer *pPlayer)
{
	if (Alone(pPlayer))
		return true;
	const charlink_t &L = s_Link[pPlayer->entindex()];
	return L.pBound == (void *)pPlayer && L.Ready && !strcmp(L.Id, MSChar_Id(pPlayer));
}

// What others read on the plaque of each player (ARP_Core.sma, H9_PlaquePlayer): said when it changes, and again every few seconds
#define CHARLINK_SAY 1.0f
#define CHARLINK_AGAIN 10.0f
static void SayLevels()
{
	static struct
	{
		int Level;
		char Title[32];
		float At;
	} s_Said[MAXPLAYERS + 1];
	static float s_Next;
	if (gpGlobals->time < s_Next && s_Next < gpGlobals->time + 5) // not a clock of an earlier map
		return;
	s_Next = gpGlobals->time + CHARLINK_SAY;
	cvar_t *pOn = CVAR_GET_POINTER("arp_h9_plaque_level"); // not there: ARP_Core does not run
	if (!pOn || !pOn->value)
		return;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = LinkPlayer(idx);
		if (!pPlayer || (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) && !MSProbe_Bots()))
		{
			s_Said[idx].At = -CHARLINK_AGAIN; // whoever comes into this slot is told at once
			continue;
		}
		int Level = -1;
		char szTitle[32] = "";
		if (pPlayer->m_CharacterState == CHARSTATE_LOADED)
		{
			Level = pPlayer->SkillAvg();
			int n = 0;
			for (const char *p = pPlayer->GetTitle(); p && *p && n < (int)sizeof(szTitle) - 1; p++)
				if (*p != '"' && *p != ';' && (unsigned char)*p >= ' ')
					szTitle[n++] = *p;
			szTitle[n] = 0;
		}
		if (Level == s_Said[idx].Level && !strcmp(szTitle, s_Said[idx].Title) && gpGlobals->time >= s_Said[idx].At && gpGlobals->time < s_Said[idx].At + CHARLINK_AGAIN)
			continue;
		s_Said[idx].Level = Level;
		strcpy(s_Said[idx].Title, szTitle);
		s_Said[idx].At = gpGlobals->time;
		SERVER_COMMAND(UTIL_VarArgs("arp_h9_level %d %d \"%s\"\n", idx, Level, szTitle));
	}
}

void MSCharLink_Think()
{
	if (!MSHost_Adventure())
		return;
	SayLevels();
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = LinkPlayer(idx);
		charlink_t &L = s_Link[idx];
		if (L.pBound != (void *)pPlayer)
		{
			memset(&L, 0, sizeof(L));
			L.pBound = pPlayer;
		}
		if (!pPlayer || Alone(pPlayer) || MSCharLink_Ready(pPlayer))
			continue;
		if (gpGlobals->time < L.Next && L.Next < gpGlobals->time + 5) // not a clock of an earlier map
			continue;
		L.Next = gpGlobals->time + CHARLINK_TRY;
		_snprintf(L.Id, sizeof(L.Id) - 1, "%s", MSChar_Id(pPlayer));
		L.Ready = Ask("arp_h9_char", pPlayer, L.Id) != 0;
	}
}

// The character in play leaves the world: its record is saved and let go
void MSCharLink_Out(CBasePlayer *pPlayer)
{
	if (Alone(pPlayer))
		return;
	Ask("arp_h9_char_out", pPlayer, "");
	s_Link[pPlayer->entindex()].Ready = false;
}

bool MSCharLink_MayDelete(CBasePlayer *pPlayer, const char *pszId, msstring &Why)
{
	if (!pszId[0] || Ask("arp_h9_char_del", pPlayer, pszId) != 0)
		return true;
	Why = CVAR_GET_STRING("arp_h9_char_why");
	if (!Why.len())
		Why = "That character cannot be deleted now";
	return false;
}

static void Cmd_Char()
{
	CBasePlayer *pPlayer = LinkPlayer(atoi(CMD_ARGV(1)));
	if (!pPlayer || !MSProbe_Bots())
		return;
	char szWhat[16];
	_snprintf(szWhat, sizeof(szWhat) - 1, "%s", CMD_ARGC() > 2 ? CMD_ARGV(2) : "");
	szWhat[sizeof(szWhat) - 1] = 0;
	if (!stricmp(szWhat, "leave"))
		MSCharWin_Command(pPlayer->edict(), "9");
	else if (!stricmp(szWhat, "stay"))
		MSCharWin_Stay(pPlayer->edict());
	else if (szWhat[0])
		MSCharWin_Command(pPlayer->edict(), szWhat);
	const char *pszId = MSChar_Id(pPlayer);
	g_engfuncs.pfnServerPrint(UTIL_VarArgs("mschar: player %d slot %d %s \"%s\" id %s record %s spectates %d drawn %d\n", pPlayer->entindex(), pPlayer->m_CharacterNum + 1,
		pPlayer->m_CharacterState == CHARSTATE_LOADED ? "loaded" : "none", pPlayer->m_DisplayName.c_str(), *pszId ? pszId : "-", MSCharLink_Ready(pPlayer) ? "ready" : "waits",
		(int)pPlayer->pev->iuser1, FBitSet(pPlayer->pev->effects, EF_NODRAW) ? 0 : 1));
}

void MSCharLink_Attach() { REG_SVR_COMMAND("msscript_char", Cmd_Char); }
