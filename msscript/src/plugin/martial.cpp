// msscript: a character's Martial Arts level unlocks the moves of TS's bare hands, on adventure and roleplay maps. From the start a character
// has the punches, the plain kick and the duck kick; the rest is in s_Moves. The game library chooses the moves (reTS dlls/ts_gun.cpp,
// CCombatAttack): one that is still locked becomes the best one of its kind the character has. It reads the locked ones from the
// player's physinfo, the key h9mv (reTS common/h9_martial.h, the same values), which the engine sends to the player's own game too, so
// that its prediction makes the same move. No key is every move: a match, a bot, a player without a character.
// The player is told as a move unlocks, once: when the level of the character in play reaches it.
//
//   msscript_martial <0|1>     (default 1) 0: every move from the start
//   msscript_martial_show      each player's level and the moves that are locked
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Stats/Stats.h"
#include "Stats/statdefs.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h"

CBaseEntity *MSHost_Entity(int idx);
bool MSHost_RoleplayMapName(const char *pszMap); // host/world.cpp
bool MSProbe_Bots(); // monprobe.cpp: a test, where a bot's character counts as a player's

static cvar_t s_On = {"msscript_martial", "1", FCVAR_SERVER};

#define MOVES_KEY "h9mv"
static const struct
{
	int Level, Locks; // Locks: H9MARTIAL_* (reTS common/h9_martial.h): 1 uppercut, 2 spin kick, 4 back kick, 8 air kicks, 16 flying side kick
	const char *Name;
} s_Moves[] = {
	{5, 1 | 2, "the uppercut and the spin kick"},
	{10, 4, "the back kick"},
	{15, 8, "the air kicks"},
	{25, 16, "the flying side kick"},
};

static float s_Next;
static struct
{
	int User, Character, Level; // whose level it is
} s_Seen[MAXPLAYERS + 1];

// the maps where a character is in play: the adventure's, and Apollo RP's (its characters are the adventure's)
static bool Here() { return MSHost_Mode() == MSMODE_ADVENTURE || MSHost_RoleplayMapName(STRING(gpGlobals->mapname)); }

static bool On() { return Here() && CVAR_GET_FLOAT(s_On.name) != 0; }

static CBasePlayer *InPlay(int idx)
{
	CBaseEntity *pEnt = MSHost_Entity(idx);
	CBasePlayer *pPlayer = pEnt && pEnt->IsPlayer() ? (CBasePlayer *)pEnt : NULL;
	return pPlayer && pPlayer->m_CharacterState == CHARSTATE_LOADED && (!FBitSet(pPlayer->pev->flags, FL_FAKECLIENT) || MSProbe_Bots()) ? pPlayer : NULL;
}

static int Locked(int Level)
{
	int Moves = 0;
	for (int i = 0; i < ARRAYSIZE(s_Moves); i++)
		if (Level < s_Moves[i].Level)
			Moves |= s_Moves[i].Locks;
	return Moves;
}

void MSMartial_MapStart()
{
	s_Next = 0;
	memset(s_Seen, 0, sizeof(s_Seen));
}

// Twice a second: the engine is told only what is new to it
void MSMartial_Think()
{
	if (!Here() || gpGlobals->time < s_Next)
		return;
	s_Next = gpGlobals->time + 0.5f;
	bool Use = On();
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT))
			continue;
		CBasePlayer *pPlayer = InPlay(i);
		int Moves = 0;
		if (pPlayer)
		{
			int Level = pPlayer->GetSkillStat(SKILL_MARTIALARTS), User = GETPLAYERUSERID(pEdict);
			Moves = Use ? Locked(Level) : 0;
			bool Same = s_Seen[i].User == User && s_Seen[i].Character == pPlayer->m_CharacterNum;
			for (int m = 0; Use && Same && m < ARRAYSIZE(s_Moves); m++)
				if (s_Seen[i].Level < s_Moves[m].Level && Level >= s_Moves[m].Level)
					pPlayer->SendEventMsg(HUDEVENT_GREEN, UTIL_VarArgs("Martial Arts %d: you have learned %s.", s_Moves[m].Level, s_Moves[m].Name));
			s_Seen[i].User = User;
			s_Seen[i].Character = pPlayer->m_CharacterNum;
			s_Seen[i].Level = Level;
		}
		else
			s_Seen[i].User = 0;
		const char *pszHas = g_engfuncs.pfnGetPhysicsKeyValue(pEdict, MOVES_KEY);
		if (atoi(pszHas ? pszHas : "") != Moves)
			g_engfuncs.pfnSetPhysicsKeyValue(pEdict, MOVES_KEY, Moves ? UTIL_VarArgs("%d", Moves) : "");
	}
}

static void Cmd_Show()
{
	SERVER_PRINT(UTIL_VarArgs("msscript_martial %g: %s\n", CVAR_GET_FLOAT(s_On.name), On() ? "the Martial Arts level unlocks the moves" : "every move from the start on this map"));
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
	{
		CBasePlayer *pPlayer = InPlay(i);
		if (!pPlayer)
			continue;
		msstring Text = UTIL_VarArgs("  %d %s: level %d, h9mv \"%s\", locked:", i, STRING(pPlayer->pev->netname), pPlayer->GetSkillStat(SKILL_MARTIALARTS),
			g_engfuncs.pfnGetPhysicsKeyValue(pPlayer->edict(), MOVES_KEY));
		int Moves = On() ? Locked(pPlayer->GetSkillStat(SKILL_MARTIALARTS)) : 0;
		for (int m = 0; m < ARRAYSIZE(s_Moves); m++)
			if (Moves & s_Moves[m].Locks)
				Text += UTIL_VarArgs(" %s (%d)%s", s_Moves[m].Name, s_Moves[m].Level, m + 1 < ARRAYSIZE(s_Moves) ? "," : "");
		Text += Moves ? "\n" : " none\n";
		SERVER_PRINT(Text.c_str());
	}
}

void MSMartial_Register() // plugin.cpp
{
	CVAR_REGISTER(&s_On);
	REG_SVR_COMMAND("msscript_martial_show", Cmd_Show);
}
