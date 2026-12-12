// msscript: the spawn gate. On an adventure map a player who has not chosen a character stays a spectator, as Classic's
// (a player without a character spectates and cannot play) and H9's rally mode's (H9RallyRespawnRefused) are:
//   - TS puts every joiner into spectate itself (CTSGameRules::InitHUD) and lets a spectator into play only by the
//     client's "respawn" command (fire), after its respawn gate. The plugin refuses that command (and jointeam and
//     changeteam, which a team menu would send) with MRES_SUPERCEDE while the character is not loaded.
//   - The gated player's view is held at a spot: the map's info_ms_charselect (origin and angles), else the first
//     info_player_deathmatch (or info_player_start) at eye height. The spectator is put in roaming mode at the spot and
//     frozen (FL_FROZEN: the engine zeroes a frozen player's buttons, so jump cannot cycle the observer modes and
//     fire does not move him), and his origin is put back every frame if anything moved it.
//   - Once the character is loaded the hold is let go and he is told to press fire. With Apollo RP's arp_h9_autospawn on (ARP_H9Gate.sma)
//     he is brought into play instead: TS's "respawn" is sent for him every SPAWNGATE_WAKE seconds until he is in play (TS takes it once
//     its respawn gate has passed), with H9Go "aboard", which shuts the welcome window and the weapon menu (reTS cl_dll/h9_travel.cpp).
//     Not while the character window is up (a class to pick), and never while TS holds him for the next round (reTS's award byte 1).
// Bots are never gated. A player already alive without a character (the plugin loaded mid-game) is left alone; one whose
// character leaves the world is put into spectate as it goes (charwindow.cpp).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/character.h"
#include "rets_api.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();
bool MSCharWin_Up(CBasePlayer *pPlayer); // charwindow.cpp

#define SPAWNGATE_CLASS "info_ms_charselect"
#define SPAWNGATE_EYE 28.0f // a start's origin is the middle of the player's hull
#define OBS_ROAMING_MODE 3 // pm_shared.h OBS_ROAMING
#define SPAWNGATE_WAKE 0.5f // seconds between two "respawn" commands to a player brought into play
#define SPAWNGATE_WAKE_GIVE 40.0f // for this long at most

struct gate_t
{
	void *pBound; // the stand-in this state is for: a new one (a join, a map) starts afresh
	bool Held;	  // our hold is on this player (FL_FROZEN set by us)
	float NextSay;
	float WakeUntil; // arp_h9_autospawn: he is brought into play until then (0: he is not)
	float NextWake;
};
static gate_t s_Gate[MAXPLAYERS + 1];
static int s_MsgGo;

static bool s_HaveSpot;
static bool s_SpotFromMap;
static Vector s_SpotOrigin, s_SpotAngles;

static CBasePlayer *GatePlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

// Whether this player has to choose a character before playing: an adventure map, the plugin's slots, a human with an
// id to keep a character by (the window's own test, charwindow.cpp Chooses), and no character loaded
static bool Gated(CBasePlayer *pPlayer)
{
	if (!pPlayer || !MSHost_Adventure() || !MSChar_SlotsOn() || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
		return false;
	if (pPlayer->m_CharacterState == CHARSTATE_LOADED)
		return false;
	return MSHost_CharacterID(pPlayer).len() > 0;
}

static void Say(CBasePlayer *pPlayer, int idx, bool Always)
{
	if (!Always && gpGlobals->time < s_Gate[idx].NextSay && gpGlobals->time > s_Gate[idx].NextSay - 5.0f)
		return;
	s_Gate[idx].NextSay = gpGlobals->time + 1.0f;
	CLIENT_PRINTF(pPlayer->edict(), print_center, "Choose a character to start playing\n");
}

// The map's entity text, from its BSP: the game has no class for info_ms_charselect, so the engine drops the entity
// ("No spawn function") before any hook sees it, and the spot is read from the file instead
bool ReadBSP(const char *pszMap, char **ppText, int *pLen, byte **ppFile)
{
	char cPath[128];
	_snprintf(cPath, sizeof(cPath), "maps/%s.bsp", pszMap);
	int Size = 0;
	byte *pFile = g_engfuncs.pfnLoadFileForMe(cPath, &Size);
	if (!pFile)
		return false;
	const int *pHeader = (const int *)pFile; // version, then each lump's offset and length; the entities are the first
	if (Size < 12 || pHeader[1] < 0 || pHeader[2] <= 0 || pHeader[1] + pHeader[2] > Size)
	{
		g_engfuncs.pfnFreeFile(pFile);
		return false;
	}
	*ppFile = pFile;
	*ppText = (char *)pFile + pHeader[1];
	*pLen = pHeader[2];
	return true;
}

// The first quoted string at or after p (up to End), copied into Out
const char *Quoted(const char *p, const char *End, char *Out, int Size)
{
	while (p < End && *p != '"' && *p != '}')
		p++;
	if (p >= End || *p != '"')
		return NULL;
	p++;
	int n = 0;
	while (p < End && *p != '"')
	{
		if (n < Size - 1)
			Out[n++] = *p;
		p++;
	}
	Out[n] = 0;
	return p < End ? p + 1 : NULL;
}

static void FindMapSpot(const char *pszMap)
{
	char *pText;
	int Len;
	byte *pFile;
	if (!ReadBSP(pszMap, &pText, &Len, &pFile))
		return;
	const char *p = pText, *End = pText + Len;
	while (p < End && !s_SpotFromMap)
	{
		while (p < End && *p != '{')
			p++;
		if (p >= End)
			break;
		p++;
		bool Ours = false, HaveOrigin = false;
		Vector Origin(0, 0, 0), Angles(0, 0, 0);
		char Key[64], Value[128];
		while (p < End)
		{
			const char *q = Quoted(p, End, Key, sizeof(Key));
			if (!q)
			{
				while (p < End && *p != '}')
					p++;
				p++;
				break;
			}
			q = Quoted(q, End, Value, sizeof(Value));
			if (!q)
				break;
			p = q;
			if (!stricmp(Key, "classname"))
				Ours = !stricmp(Value, SPAWNGATE_CLASS);
			else if (!stricmp(Key, "origin"))
				HaveOrigin = sscanf(Value, "%f %f %f", &Origin.x, &Origin.y, &Origin.z) == 3;
			else if (!stricmp(Key, "angles"))
				sscanf(Value, "%f %f %f", &Angles.x, &Angles.y, &Angles.z);
			else if (!stricmp(Key, "angle"))
				Angles.y = (float)atof(Value);
		}
		if (Ours && HaveOrigin)
		{
			s_SpotOrigin = Origin;
			s_SpotAngles = Vector(Angles.x, Angles.y, 0);
			s_HaveSpot = s_SpotFromMap = true;
			ALERT(at_console, "msscript: spawn gate: info_ms_charselect at %.0f %.0f %.0f, yaw %.0f\n", Origin.x, Origin.y, Origin.z, Angles.y);
		}
	}
	g_engfuncs.pfnFreeFile(pFile);
}

// The world spawns (a new map): no spot yet, and the mapper's, if there is one, read
void MSSpawnGate_MapStart(const char *pszMap)
{
	s_HaveSpot = s_SpotFromMap = false;
	memset(s_Gate, 0, sizeof(s_Gate));
	s_MsgGo = 0;
	FindMapSpot(pszMap);
}

// Without the entity: the first deathmatch start, else the first start, at eye height, looking along its angles
static void FindSpot()
{
	static const char *s_Classes[] = {"info_player_deathmatch", "info_player_start"};
	for (int i = 0; i < 2; i++)
	{
		edict_t *pStart = FIND_ENTITY_BY_STRING(NULL, "classname", s_Classes[i]);
		if (FNullEnt(pStart))
			continue;
		s_SpotOrigin = pStart->v.origin + Vector(0, 0, SPAWNGATE_EYE);
		s_SpotAngles = Vector(0, pStart->v.angles.y, 0);
		s_HaveSpot = true;
		ALERT(at_console, "msscript: spawn gate: no info_ms_charselect, the view is at the first %s (%.0f %.0f %.0f)\n", s_Classes[i], s_SpotOrigin.x, s_SpotOrigin.y, s_SpotOrigin.z);
		return;
	}
	s_HaveSpot = false;
}

// A player's console command: false to let it through; true when it is refused (the caller supercedes it)
bool MSSpawnGate_Command(edict_t *pEdict)
{
	const char *pszCmd = CMD_ARGV(0);
	if (!pszCmd || (stricmp(pszCmd, "respawn") && stricmp(pszCmd, "jointeam") && stricmp(pszCmd, "changeteam")))
		return false;
	int idx = ENTINDEX(pEdict);
	CBasePlayer *pPlayer = GatePlayer(idx);
	if (!Gated(pPlayer))
		return false;
	Say(pPlayer, idx, false);
	return true;
}

static void Hold(CBasePlayer *pPlayer, gate_t &G)
{
	entvars_t *pev = pPlayer->pev;
	if (!s_HaveSpot)
		return;
	if (!G.Held)
	{
		// Put at the spot, looking along its angles, once: the mouse is the player's after that, the engine's freeze keeps
		// the position
		G.Held = true;
		pev->angles = pev->v_angle = s_SpotAngles;
		pev->fixangle = 1;
		ALERT(at_console, "msscript: spawn gate: %s waits at the character spot\n", STRING(pev->netname));
	}
	pev->flags |= FL_FROZEN;
	pev->iuser1 = OBS_ROAMING_MODE;
	pev->iuser2 = 0;
	pev->velocity = Vector(0, 0, 0);
	if ((pev->origin - s_SpotOrigin).Length() > 0.5f)
		UTIL_SetOrigin(pev, s_SpotOrigin);
}

// Apollo RP's arp_h9_autospawn (ARP_H9Gate.sma): 0, or not there, and the player presses fire himself
static bool AutoSpawn()
{
	cvar_t *pCvar = CVAR_GET_POINTER("arp_h9_autospawn");
	return pCvar && pCvar->value != 0;
}

static void Release(CBasePlayer *pPlayer, gate_t &G)
{
	if (!G.Held)
		return;
	G.Held = false;
	pPlayer->pev->flags &= ~FL_FROZEN;
	if (pPlayer->pev->iuser1 && AutoSpawn()) // still a spectator: brought into play (Wake)
	{
		G.WakeUntil = gpGlobals->time + SPAWNGATE_WAKE_GIVE;
		G.NextWake = 0;
	}
	else if (pPlayer->pev->iuser1 && !MSNote_Banner(pPlayer->edict(), "ms.gate", "Press Fire to play", 0xE6E6E6, 3.0f, 300)) // told what is left to do (H9: H9's banner first)
		CLIENT_PRINTF(pPlayer->edict(), print_center, "Press Fire to play\n");
	ALERT(at_console, "msscript: spawn gate: %s has a character, the view is free\n", STRING(pPlayer->pev->netname));
}

// TS's "respawn", the command fire sends, for a player whose character has just been chosen, until he is in play
static void Wake(CBasePlayer *pPlayer, gate_t &G)
{
	if (!G.WakeUntil)
		return;
	if (!pPlayer->pev->iuser1 || gpGlobals->time > G.WakeUntil || !AutoSpawn())
	{
		G.WakeUntil = 0;
		return;
	}
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (pReTS && pReTS->GetAward && pReTS->GetAward(pPlayer->edict()) == 1) // TS holds him until the next round
	{
		G.WakeUntil = 0;
		return;
	}
	if (gpGlobals->time < G.NextWake || MSCharWin_Up(pPlayer))
		return;
	G.NextWake = gpGlobals->time + SPAWNGATE_WAKE;
	if (!s_MsgGo)
		s_MsgGo = GET_USER_MSG_ID(PLID, "H9Go", NULL);
	if (s_MsgGo > 0)
	{
		MESSAGE_BEGIN(MSG_ONE, s_MsgGo, NULL, pPlayer->edict());
		WRITE_STRING("aboard");
		WRITE_STRING("");
		MESSAGE_END();
	}
	CLIENT_COMMAND(pPlayer->edict(), "respawn\n");
}

// Every frame
void MSSpawnGate_Think()
{
	if (!MSHost_Adventure())
		return;
	if (!s_HaveSpot)
		FindSpot();
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = GatePlayer(idx);
		gate_t &G = s_Gate[idx];
		if (G.pBound != (void *)pPlayer)
		{
			memset(&G, 0, sizeof(G));
			G.pBound = pPlayer;
		}
		if (!pPlayer)
			continue;
		// Held only while a spectator: a player in play (already alive when the plugin came) is left alone
		if (Gated(pPlayer) && pPlayer->pev->iuser1)
			Hold(pPlayer, G);
		else
		{
			Release(pPlayer, G);
			Wake(pPlayer, G);
		}
	}
}

void MSSpawnGate_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_Gate[idx], 0, sizeof(gate_t));
}
