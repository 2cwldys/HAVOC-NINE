// msscript: death and checkpoints, the genre's rules. A death costs nothing: the character keeps every item, its gold and
// its experience (nothing in the plugin takes any of them on death; the equipped weapons come back with the next life,
// equip.cpp). The player waits a few seconds, then comes back at the last checkpoint they reached on the map (facing the
// checkpoint's angles), else at TS's own player starts.
//   - Checkpoints are the map's info_ms_checkpoint entities, read from the BSP's entity text as spawngate.cpp reads its
//     spot (the game links the class to a plain point so the engine keeps it, but a plugin never sees it spawn).
//       radius   how near counts as reached (default DEATH_CP_RADIUS, flat distance; 72 units up or down at most)
//       angles   the way a player faces when they come back there
//       targetname  its name, in the console log, and by which it is fired
//       when     fired: it counts only after it is fired (by a map entity that targets it, a strike entity's target or
//                msscript_strike fire; strike.cpp's name bus); a strike reset makes it wait again. Default: always
//   - Reaching one says "Checkpoint reached" once and is remembered for the map, by the character's id (so a player who
//     leaves and joins again keeps it). It is forgotten when the map changes. It is not saved with the character: a
//     checkpoint means a place on one map, and a saved one would put a player on a map that has moved on.
//   - TS holds a dead player in spectate until its own gate passes (respawntime, at least 5 seconds) and then wants a press
//     of fire (the "respawn" command). The plugin refuses that command until its own wait is over, and then sends the
//     command itself, so nobody has to press anything.
//   - The character is saved at the death and at the respawn.
// Bots are left alone (TS and RCBot respawn them).
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/character.h"
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
bool MSNote_Banner(edict_t *pEdict, const char *pszSlot, const char *pszText, int Colour, float Hold, int y); // statsheet.cpp
void MSNote_Center(edict_t *pEdict, const char *pszText); // statsheet.cpp

CBaseEntity *MSHost_Entity(int idx);
bool ReadBSP(const char *pszMap, char **ppText, int *pLen, byte **ppFile); // spawngate.cpp
const char *Quoted(const char *p, const char *End, char *Out, int Size);	// spawngate.cpp

// The numbers
#define DEATH_RESPAWN_DELAY 5.0f // seconds from the death to the respawn
#define DEATH_CP_RADIUS 96.0f	 // a checkpoint's reach when the map gives no radius
#define DEATH_CP_HEIGHT 72.0f	 // how far above or below it still counts
#define DEATH_RESEND 1.0f		 // seconds between the plugin's "respawn" commands to a waiting player
#define DEATH_CP_MAX 32
#define DEATH_MEM_MAX 64

#define DEATH_CLASS "info_ms_checkpoint"

struct checkpoint_t
{
	Vector Origin, Angles;
	float Radius;
	char Name[48];
	bool WhenFired; // when fired: it counts only once the strike's name bus fires it (strike.cpp's MSDeath_Signal)
	bool Off;		// waiting for that fire
};
static checkpoint_t s_Cp[DEATH_CP_MAX];
static int s_CpCount;

struct deathmem_t // the checkpoint a character reached on this map
{
	char Id[64];
	int Cp;
};
static deathmem_t s_Mem[DEATH_MEM_MAX];
static int s_MemCount;

struct deathstate_t
{
	void *pBound; // the stand-in this state is for: a new one starts afresh
	bool WasAlive;
	float DiedAt; // 0: not waiting for a respawn
	float NextCmd;
	float NextSay;
	int Cp;		  // the checkpoint reached (-1: none)
	char Id[64];
};
static deathstate_t s_State[MAXPLAYERS + 1];

static CBasePlayer *DeathPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

// Whether these rules are for this player: an adventure map and a human. Apollo RP's maps keep Apollo RP's respawns
static bool Ours(CBasePlayer *pPlayer)
{
	return pPlayer && MSHost_Adventure() && MSHost_Mode() != MSMODE_RP && !FBitSet(pPlayer->pev->flags, FL_FAKECLIENT);
}

static deathmem_t *FindMem(const char *pszId, bool Make)
{
	if (!pszId || !pszId[0])
		return NULL;
	for (int i = 0; i < s_MemCount; i++)
		if (!strcmp(s_Mem[i].Id, pszId))
			return &s_Mem[i];
	if (!Make || s_MemCount >= DEATH_MEM_MAX)
		return NULL;
	deathmem_t &M = s_Mem[s_MemCount++];
	strncpy(M.Id, pszId, sizeof(M.Id) - 1);
	M.Id[sizeof(M.Id) - 1] = 0;
	M.Cp = -1;
	return &M;
}

static void Save(CBasePlayer *pPlayer)
{
	if (pPlayer->m_CharacterState == CHARSTATE_LOADED)
		MSHost_CharacterSave(pPlayer);
}

// The world spawns (a new map): the checkpoints of this map's BSP, and nobody has reached any
void MSDeath_MapStart(const char *pszMap)
{
	s_CpCount = 0;
	s_MemCount = 0;
	memset(s_State, 0, sizeof(s_State));
	char *pText;
	int Len;
	byte *pFile;
	if (!ReadBSP(pszMap, &pText, &Len, &pFile))
		return;
	const char *p = pText, *End = pText + Len;
	while (p < End && s_CpCount < DEATH_CP_MAX)
	{
		while (p < End && *p != '{')
			p++;
		if (p >= End)
			break;
		p++;
		bool Ours = false, HaveOrigin = false, WhenFired = false;
		Vector Origin(0, 0, 0), Angles(0, 0, 0);
		float Radius = DEATH_CP_RADIUS;
		char Name[48] = "";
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
				Ours = !stricmp(Value, DEATH_CLASS);
			else if (!stricmp(Key, "origin"))
				HaveOrigin = sscanf(Value, "%f %f %f", &Origin.x, &Origin.y, &Origin.z) == 3;
			else if (!stricmp(Key, "angles"))
				sscanf(Value, "%f %f %f", &Angles.x, &Angles.y, &Angles.z);
			else if (!stricmp(Key, "angle"))
				Angles.y = (float)atof(Value);
			else if (!stricmp(Key, "radius"))
				Radius = (float)atof(Value);
			else if (!stricmp(Key, "when"))
				WhenFired = !stricmp(Value, "fired");
			else if (!stricmp(Key, "targetname"))
			{
				strncpy(Name, Value, sizeof(Name) - 1);
				Name[sizeof(Name) - 1] = 0;
			}
		}
		if (Ours && HaveOrigin)
		{
			checkpoint_t &C = s_Cp[s_CpCount];
			C.Origin = Origin;
			C.Angles = Vector(0, Angles.y, 0);
			C.Radius = Radius > 8.0f ? Radius : DEATH_CP_RADIUS;
			strcpy(C.Name, Name);
			C.WhenFired = C.Off = WhenFired;
			ALERT(at_console, "msscript: checkpoint %d%s%s at %.0f %.0f %.0f, yaw %.0f, radius %.0f%s\n", s_CpCount, Name[0] ? " " : "", Name, Origin.x, Origin.y, Origin.z,
				  Angles.y, C.Radius, WhenFired ? ", counts once fired" : "");
			s_CpCount++;
		}
	}
	g_engfuncs.pfnFreeFile(pFile);
	if (!s_CpCount)
		ALERT(at_console, "msscript: no info_ms_checkpoint in %s, a respawn is at TS's player starts\n", pszMap);
}

// strike.cpp's name bus: a "when fired" checkpoint of this name counts from now
void MSDeath_Signal(const char *pszName)
{
	for (int i = 0; i < s_CpCount && pszName && pszName[0]; i++)
		if (s_Cp[i].Off && !stricmp(s_Cp[i].Name, pszName))
		{
			s_Cp[i].Off = false;
			ALERT(at_console, "msscript: checkpoint %d %s is fired, it counts from now\n", i, s_Cp[i].Name);
		}
}

// strike.cpp's reset of the whole strike: the "when fired" checkpoints wait again (what players reached stays)
void MSDeath_StrikeReset()
{
	for (int i = 0; i < s_CpCount; i++)
		s_Cp[i].Off = s_Cp[i].WhenFired;
}

static void PlaceAt(CBasePlayer *pPlayer, const checkpoint_t &C)
{
	entvars_t *pev = pPlayer->pev;
	UTIL_SetOrigin(pev, C.Origin);
	pev->velocity = Vector(0, 0, 0);
	pev->angles = pev->v_angle = C.Angles;
	pev->fixangle = 1;
}

static void Reach(CBasePlayer *pPlayer, deathstate_t &S)
{
	if (!s_CpCount || !Alive(pPlayer))
		return;
	const Vector &O = pPlayer->pev->origin;
	for (int i = 0; i < s_CpCount; i++)
	{
		if (i == S.Cp || s_Cp[i].Off)
			continue;
		const checkpoint_t &C = s_Cp[i];
		float dx = O.x - C.Origin.x, dy = O.y - C.Origin.y, dz = O.z - C.Origin.z;
		if (dx * dx + dy * dy > C.Radius * C.Radius || dz > DEATH_CP_HEIGHT || dz < -DEATH_CP_HEIGHT)
			continue;
		S.Cp = i;
		deathmem_t *pMem = FindMem(S.Id, true);
		if (pMem)
			pMem->Cp = i;
		MSEventLog_Notice(pPlayer->edict(), MSLOG_GOOD, "Checkpoint reached");
		ALERT(at_console, "msscript: %s reached checkpoint %d %s\n", STRING(pPlayer->pev->netname), i, C.Name);
		return;
	}
}

static void Bind(CBasePlayer *pPlayer, deathstate_t &S)
{
	memset(&S, 0, sizeof(S));
	S.pBound = pPlayer;
	S.Cp = -1;
	S.WasAlive = Alive(pPlayer); // a player already in play when the plugin came is not a respawn
	msstring Id = MSHost_CharacterID(pPlayer);
	if (Id.len())
	{
		strncpy(S.Id, Id.c_str(), sizeof(S.Id) - 1);
		deathmem_t *pMem = FindMem(S.Id, false);
		if (pMem)
			S.Cp = pMem->Cp;
	}
}

// Every frame
void MSDeath_Think()
{
	if (!MSHost_Adventure())
		return;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = DeathPlayer(idx);
		deathstate_t &S = s_State[idx];
		if (S.pBound != (void *)pPlayer)
		{
			if (pPlayer)
				Bind(pPlayer, S);
			else
				memset(&S, 0, sizeof(S));
			continue;
		}
		if (!Ours(pPlayer) || pPlayer->m_CharacterState != CHARSTATE_LOADED)
		{
			S.DiedAt = 0;
			S.WasAlive = pPlayer && Alive(pPlayer);
			continue;
		}
		if (!S.Id[0]) // the id came after the join (the character is chosen now)
		{
			msstring Id = MSHost_CharacterID(pPlayer);
			if (Id.len())
			{
				strncpy(S.Id, Id.c_str(), sizeof(S.Id) - 1);
				deathmem_t *pMem = FindMem(S.Id, false);
				if (pMem && S.Cp < 0)
					S.Cp = pMem->Cp;
			}
		}
		bool Living = Alive(pPlayer);
		if (S.WasAlive && !Living && (pPlayer->pev->deadflag != DEAD_NO || pPlayer->pev->health <= 0))
		{
			S.DiedAt = gpGlobals->time;
			S.NextCmd = gpGlobals->time + DEATH_RESPAWN_DELAY;
			Save(pPlayer);
			MSNote_Center(pPlayer->edict(), "You died. You will be back in a few seconds\n");
			ALERT(at_console, "msscript: %s died, saved; back in %.0f s\n", STRING(pPlayer->pev->netname), DEATH_RESPAWN_DELAY);
		}
		else if (!S.WasAlive && Living)
		{
			// A new life (after a death, or the first one after the character was chosen)
			if (S.Cp >= 0 && S.Cp < s_CpCount)
			{
				PlaceAt(pPlayer, s_Cp[S.Cp]);
				ALERT(at_console, "msscript: %s is back at checkpoint %d\n", STRING(pPlayer->pev->netname), S.Cp);
			}
			if (S.DiedAt)
				Save(pPlayer);
			S.DiedAt = 0;
		}
		S.WasAlive = Living;
		if (S.DiedAt && !Living && pPlayer->pev->iuser1 && gpGlobals->time >= S.DiedAt + DEATH_RESPAWN_DELAY && gpGlobals->time >= S.NextCmd)
		{
			// TS wants the "respawn" command from the player; the plugin sends it for them
			S.NextCmd = gpGlobals->time + DEATH_RESEND;
			CLIENT_COMMAND(pPlayer->edict(), "respawn\n");
		}
		if (Living)
			Reach(pPlayer, S);
	}
}

// A player's console command: true when it is refused (the caller supercedes it)
bool MSDeath_Command(edict_t *pEdict)
{
	const char *pszCmd = CMD_ARGV(0);
	if (!pszCmd || stricmp(pszCmd, "respawn"))
		return false;
	int idx = ENTINDEX(pEdict);
	CBasePlayer *pPlayer = DeathPlayer(idx);
	if (!Ours(pPlayer) || idx > MAXPLAYERS)
		return false;
	deathstate_t &S = s_State[idx];
	if (!S.DiedAt || gpGlobals->time >= S.DiedAt + DEATH_RESPAWN_DELAY)
		return false;
	if (gpGlobals->time >= S.NextSay)
	{
		S.NextSay = gpGlobals->time + 1.0f;
		// H9: H9's banner, the centre line only for a game without it
		int Left = (int)(S.DiedAt + DEATH_RESPAWN_DELAY - gpGlobals->time) + 1;
		if (!MSNote_Banner(pEdict, "ms.death", UTIL_VarArgs("Back in %d seconds", Left), 0xFF9C9C, 1.4f, 300))
			CLIENT_PRINTF(pEdict, print_center, UTIL_VarArgs("Back in %d seconds\n", Left));
	}
	return true;
}

// For travel.cpp: whether this player has reached a checkpoint of this map
bool MSDeath_HasCheckpoint(int idx)
{
	return idx >= 1 && idx <= MAXPLAYERS && s_State[idx].Cp >= 0 && s_State[idx].Cp < s_CpCount;
}

void MSDeath_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_State[idx], 0, sizeof(deathstate_t));
}
