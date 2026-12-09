// msscript: console probes for monsters that stand still (MN, adv_mars v2), kept as test tools. Both commands are the server
// console's (REG_SVR_COMMAND): a client cannot run them, not even through the plugin's client commands (plugin.cpp
// ClientCommand knows neither); rcon is the server's own. docs/COMMANDS.txt has them.
//
// msscript_probe: every live script monster with its origin, size, movetype, ground and fly flags, its velocity, its
//   enemy, and whether its hull starts in solid (a monster-hull trace from its origin to its origin) and how far its
//   feet are above the floor below it, its sequence and its body (setmodelbody's submodels).
// msscript_probe_bots: see below.
// msscript_probe_char <player index> [key | gold <n>]: the player's character, after the key was pressed in the character window as ts_character does it.
// msscript_tp <player index> <x> <y> <z>: puts a player (a bot) there, to give monsters a target in a test.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "Script.h"
#include "../character/inventory.h"
#include "../character/character.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

CBaseEntity *MSHost_Entity(int idx);
#define PROBE_MAX_ENTS 2048

static void Cmd_Probe()
{
	int n = 0;
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < PROBE_MAX_ENTS; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free)
			continue;
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || FBitSet(pEnt->pev->effects, EF_NODRAW))
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		if (!pMonster->IsAlive())
			continue;
		entvars_t *pev = pMonster->pev;
		TraceResult tr;
		TRACE_MONSTER_HULL(pEdict, pev->origin, pev->origin, ignore_monsters, pEdict, &tr); // the world and brushes only
		bool Solid = tr.fStartSolid || tr.fAllSolid;
		CBaseEntity *pIn = tr.pHit ? CBaseEntity::Instance(tr.pHit) : NULL;
		TraceResult down;
		UTIL_TraceLine(pev->origin + Vector(0, 0, 2), pev->origin - Vector(0, 0, 1024), ignore_monsters, pEdict, &down);
		float Floor = (pev->origin.z + pev->mins.z) - down.vecEndPos.z;
		CBaseEntity *pEnemy = pMonster->m_hEnemy;
		SERVER_PRINT(UTIL_VarArgs("msprobe: #%d %s at (%.0f %.0f %.0f) size (%.0f %.0f %.0f)-(%.0f %.0f %.0f) mt %d%s%s vel %.0f solid %s%s%s feet %.0f above floor, enemy %s, sees %d, hunting %s, seq %d, body %d\n",
			i, pMonster->DisplayName(), pev->origin.x, pev->origin.y, pev->origin.z, pev->mins.x, pev->mins.y, pev->mins.z, pev->maxs.x, pev->maxs.y, pev->maxs.z,
			pev->movetype, FBitSet(pev->flags, FL_ONGROUND) ? " onground" : "", FBitSet(pev->flags, FL_FLY) ? " fly" : "", pev->velocity.Length(),
			Solid ? "YES" : "no", Solid && pIn ? " in " : "", Solid && pIn ? STRING(pIn->pev->classname) : "", Floor, pEnemy ? pEnemy->DisplayName() : "none", pMonster->m_EnemyListNum, pMonster->GetFirstScriptVar("IS_HUNTING"), pev->sequence, pev->body));
		// the move it wants: a monster-hull trace 24 units toward its move destination, as MoveExecute does
		if (pMonster->HasConditions(MONSTER_HASMOVEDEST))
		{
			Vector Dir = (pMonster->m_MoveDest.Origin - pev->origin).Normalize();
			TraceResult mv;
			TRACE_MONSTER_HULL(pEdict, pev->origin, pev->origin + Dir * 24, dont_ignore_monsters, pEdict, &mv);
			CBaseEntity *pHit = mv.pHit ? CBaseEntity::Instance(mv.pHit) : NULL;
			SERVER_PRINT(UTIL_VarArgs("msprobe:   #%d dest (%.0f %.0f %.0f) %.0f away, step: fraction %.2f%s%s hit %s #%d, speed %.1f\n", i, pMonster->m_MoveDest.Origin.x, pMonster->m_MoveDest.Origin.y,
				pMonster->m_MoveDest.Origin.z, (pMonster->m_MoveDest.Origin - pev->origin).Length(), mv.flFraction, mv.fStartSolid ? " startsolid" : "", mv.fAllSolid ? " allsolid" : "",
				pHit ? STRING(pHit->pev->classname) : "nothing", mv.pHit ? ENTINDEX(mv.pHit) : -1, pMonster->m_flGroundSpeed));
		}
		n++;
	}
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (pEdict && !pEdict->free && pEdict->pvPrivateData && STRING(pEdict->v.netname)[0])
			SERVER_PRINT(UTIL_VarArgs("msprobe: player %d %s at (%.0f %.0f %.0f), hp %.0f\n", i, STRING(pEdict->v.netname), pEdict->v.origin.x, pEdict->v.origin.y, pEdict->v.origin.z, pEdict->v.health));
	}
	SERVER_PRINT(UTIL_VarArgs("msprobe: %d monsters at %.1f s\n", n, gpGlobals->time));
}

static void Cmd_Tp()
{
	if (CMD_ARGC() < 5)
	{
		SERVER_PRINT("usage: msscript_tp <player index> <x> <y> <z>\n");
		return;
	}
	int idx = atoi(CMD_ARGV(1));
	if (idx < 1 || idx > gpGlobals->maxClients)
		return;
	edict_t *pEdict = INDEXENT(idx);
	if (!pEdict || pEdict->free || !pEdict->pvPrivateData)
	{
		SERVER_PRINT("msscript_tp: no such player\n");
		return;
	}
	Vector At(atof(CMD_ARGV(2)), atof(CMD_ARGV(3)), atof(CMD_ARGV(4)));
	pEdict->v.velocity = g_vecZero;
	SET_ORIGIN(pEdict, At);
	SERVER_PRINT(UTIL_VarArgs("msscript_tp: %s to %.0f %.0f %.0f\n", STRING(pEdict->v.netname), At.x, At.y, At.z));
}

// msscript_probe_bots 1: bots count as the strike's players (strike.cpp's Member), so a dedicated test with bots wakes
// placed monsters and is not reset as empty. Default 0: the strike is for humans with a character. A test cvar, not shown
// in the server's info (no FCVAR_SERVER). 2: they have characters too, kept as a player's are (character.cpp MSHost_CharacterID)
void MSCharWin_Command(edict_t *pEdict, const char *pszKey);
static void Cmd_Char()
{
	int idx = atoi(CMD_ARGV(1));
	CBaseEntity *pEnt = idx >= 1 && idx <= gpGlobals->maxClients ? MSHost_Entity(idx) : NULL;
	if (!pEnt || !pEnt->IsPlayer())
	{
		SERVER_PRINT("msprobe: no such player\n");
		return;
	}
	CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
	if (CMD_ARGC() > 3)
		pPlayer->m_Gold = atoi(CMD_ARGV(3));
	else if (CMD_ARGC() > 2)
		MSCharWin_Command(pPlayer->edict(), CMD_ARGV(2));
	mscharcentral_t *pCentral = MSChar_Central(pPlayer);
	SERVER_PRINT(UTIL_VarArgs("msprobe: char %d loaded=%d slot=%d level=%d gold=%d gender=%d central=%d keep=%d slots=%d cells=%d name=<%s>\n", idx, pPlayer->m_CharacterState == CHARSTATE_LOADED ? 1 : 0,
		pPlayer->m_CharacterNum + 1, (int)pPlayer->SkillAvg(), (int)pPlayer->m_Gold, (int)pPlayer->m_Gender, pCentral ? 1 : 0, pCentral && pCentral->Keep ? 1 : 0, MSChar_Slots(pPlayer), (int)pPlayer->m_Inventory.size(), pPlayer->m_DisplayName.c_str()));
	for (int s = 0; pCentral && s < MSChar_Slots(pPlayer); s++)
		if (pCentral->Slot[s].Exists)
			SERVER_PRINT(UTIL_VarArgs("msprobe:   slot %d <%s> level %d <%s> map <%s> in play on <%s> worn <%s> held %d hand <%s>\n", s + 1, pCentral->Slot[s].Name.c_str(), pCentral->Slot[s].Level, pCentral->Slot[s].Title.c_str(),
				pCentral->Slot[s].Map.c_str(), pCentral->Where[s], pCentral->Slot[s].Worn.c_str(), (int)pCentral->Slot[s].Wielded.size(), pCentral->Slot[s].Hand.c_str()));
}

static cvar_t s_Bots = {"msscript_probe_bots", "0", 0};
static cvar_t *s_pBots;
bool MSProbe_Bots() { return (s_pBots ? s_pBots->value : CVAR_GET_FLOAT(s_Bots.name)) != 0; }

void MSProbe_Register()
{
	CVAR_REGISTER(&s_Bots);
	s_pBots = CVAR_GET_POINTER(s_Bots.name);
	REG_SVR_COMMAND("msscript_probe", Cmd_Probe);
	REG_SVR_COMMAND("msscript_tp", Cmd_Tp);
	REG_SVR_COMMAND("msscript_probe_char", Cmd_Char);
}
