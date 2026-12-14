// msscript: the Sandevistan (msscript/design/implants.md, 2 and 4; the item is the Chrono Core, items/implant_sandevistan.script).
//
// Its user stays at full speed while what he sees slows down: the monsters and what they throw (host/slowmo.cpp, through
// MSSlow_SetSource: as a player's slow motion, the animation, the flight and now the script timers), and the enemy players
// (reTS's own slow-motion fields through rets_api.h, as CBasePlayer::GoSlow sets them, so their move, their animation, their
// weapons' timers and their bullets slow as under TS's slow motion). It is a flow of its own and never TS's powerup flow,
// which slows every player in sight: teammates and the user are never slowed here. Whoever was seen stays slowed until it
// ends, as with TS's. Two users at once: each stays at 1 (a user is never anyone's victim), and the others take the stronger
// slow. It ends on time, when the user dies or leaves, when an overload stuns him, and at the map's end (MSSandevistan_MapEnd).
//
// Who is an enemy player (msscript_sandevistan_players): the plugin cannot ask reTS's game rules (PlayerRelationship is not in
// rets_api.h), so at 1 (the default) a player is an enemy in a team game (gpGlobals->teamplay) when his "team" key is not the
// user's, and nobody is in a free-for-all, where the adventure's players are all on one side; at 2 every other player is, as
// TS's deathmatch has it (for tests with bots); at 0 no player is slowed.
//
// The user is told by MSImp op 3 FX (implants.md, 8) through implants.cpp's MSImplant_SendFx (a game that says _msimp 1 only). Its
// length is the implant's (MSImplant_Duration: IMPLANT_DURATION and the rolled duration stat, which is how a better tier runs longer),
// the same the core's meter counts down; an early end (death, the stop command) tells the core (MSImplant_EffectEnded).
// Everybody whose game reads MSImp (MSImplant_ClientReads, _msimp 1), the user included, is told by MSImpGhost (registered here,
// 5 bytes: byte effect 1, byte the user's entity index, byte on, short tenths it lasts) when a user's Sandevistan starts and ends,
// for its afterimages (reTS/cl_dll/h9_implantfx.cpp). A game that does not read MSImp is sent nothing.
//
// Kerenzikov and the reflex tuner (IN3, the nervous slot's passives, items/implant_kerenzikov.script and implant_reflextuner.script)
// run through the same flow: a short, milder slow of what the user sees, started by a trigger instead of a key. Their state is
// told by implants_basic.cpp's MSImplant_Passive (MSKerenzikov_Passive here) and the triggers are looked for every frame:
//  - Kerenzikov: the player starts a TS dive, wheel, wall jump or wall climb (a rising edge of reTS's stunt bits in pev->iuser4,
//    ts_stunt.h TSSTUNT_*). Slows to KERE_RATE for the implant's duration (KERE_SECONDS), a rest of its cooldown, a little load.
//  - Reflex tuner: a hit takes the health from 25% of its most or more to under it. Slows to REFLEX_RATE for REFLEX_SECONDS,
//    a rest of its cooldown, a little load.
// Both wait while the actives are locked (an overload) or the player is stunned, and while a run of his own is going; a user's
// own active (the Chrono Core) takes over from a passive's run. The look is MSIMP_FX_KERENZIKOV (amber) on the client.
//
//   msscript_sandevistan <player> [seconds] [rate]   server console, a test: starts it on a player with no item
//   msscript_sandevistan stop <player>                ends it
//   msscript_sandevistan status                       who runs it, whom it slows, and every slowed monster
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/implants.h"
#include "rets_api.h"
#include "implants_fx.h" // MSSandevistan_Use, MSImplant_SendFx (IM1)
#include "eventlog.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "mshost.h"

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();

// The numbers, first guesses for play-testing
#define SANDE_RATE 0.2f			   // what the others run at
#define SANDE_SECONDS 4.0f		   // when the item's script names no IMPLANT_DURATION, and the test command's default
#define SANDE_MAX_SECONDS 30.0f	   // the test command's cap
#define SANDE_PAUSE_BULLETS 0.25f  // at this rate or under, the victims' bullets crawl as under TS's slow pause (m_bSlowBullets 1)
#define SANDE_LOOK 0.1f			   // how often the user's sight is looked through
#define SANDE_MAXP 129			   // player slots (TS takes up to 128), as slowmo.cpp
#define KERE_RATE 0.4f			   // Kerenzikov: what the others run at
#define KERE_SECONDS 1.5f		   // its length when the item names no IMPLANT_DURATION
#define KERE_COOLDOWN 8.0f		   // and its rest, when the item names no IMPLANT_COOLDOWN
#define KERE_LOAD 8.0f			   // and its neural load
#define REFLEX_RATE 0.3f		   // the reflex tuner
#define REFLEX_SECONDS 1.0f
#define REFLEX_COOLDOWN 30.0f
#define REFLEX_LOAD 12.0f
#define REFLEX_BELOW 0.25f		   // it starts when a hit takes the health from this part of its most or more to under it
// reTS's stunt bits in pev->iuser4 (reTS/dlls/ts_stunt.h): a dive, a wheel (high or low), a wall jump or a wall climb running
#define KERE_STUNT_BITS (0x000010 | 0x000400 | 0x000800 | 0x010000 | 0x020000)

struct sande_t
{
	bool On;
	float Started, Ends, Rate;
	int UserId; // the engine's number for the user: another one in the slot is somebody else
	int Effect; // MSIMP_FX_*: whose look it has
	bool Passive; // a nervous system trigger's run (Kerenzikov, the reflex tuner), not an active's
};
// The nervous system's passives, by player: what MSKerenzikov_Passive was told and what the frame's look saw
struct trig_t
{
	bool Kere, Reflex; // installed now
	float KereSeconds, KereCool, KereLoad;
	float ReflexSeconds, ReflexCool, ReflexLoad;
	float ReadyAt; // both rest together: the next trigger waits until
	int UserId;
	int LastStunt;	  // the stunt bits of KERE_STUNT_BITS last frame
	float LastHealth; // his health last frame, 0 when he was down
};
static trig_t s_Trig[SANDE_MAXP];
static sande_t s_Sande[SANDE_MAXP];
static float s_Slowed[SANDE_MAXP];		 // the rate this flow set on a player (its victim), 0: none
static int s_SlowedId[SANDE_MAXP];		 // and who he was (his user id)
static bool s_By[SANDE_MAXP][SANDE_MAXP]; // [user][victim]: the user saw him while it ran
static float s_NextLook, s_LastTime;
static int s_MsgGhost;
static cvar_t s_Players = {"msscript_sandevistan_players", "1", FCVAR_SERVER};

static int Slots() { return min(gpGlobals->maxClients, SANDE_MAXP - 1); }

static edict_t *PlayerEdict(int idx)
{
	if (idx < 1 || idx > Slots())
		return NULL;
	edict_t *pEdict = INDEXENT(idx);
	return (pEdict && !pEdict->free && pEdict->pvPrivateData && FBitSet(pEdict->v.flags, FL_CLIENT)) ? pEdict : NULL;
}

static bool Alive(edict_t *pEdict) { return pEdict->v.deadflag == DEAD_NO && pEdict->v.health > 0 && !pEdict->v.iuser1; }

// MSImp FX to the user (implants.cpp sends it to a game that reads it)
static void SendFx(int idx, int Effect, bool On, float Rate, float Seconds)
{
	CBaseEntity *pEnt = MSHost_Entity(idx);
	if (pEnt && pEnt->IsPlayer())
		MSImplant_SendFx((CBasePlayer *)pEnt, Effect, On, On ? (int)(Rate * 100 + 0.5f) : 100, On ? Seconds : 0);
}

// MSImpGhost to every game that reads it: the user's afterimages on (for Seconds) or off
bool MSImplant_ClientReads(edict_t *pEdict); // implants.cpp
static void SendGhost(int idx, int Effect, bool On, float Seconds)
{
	if (s_MsgGhost <= 0 || idx < 1 || idx > 255)
		return;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pTo = INDEXENT(i);
		if (!pTo || pTo->free || !FBitSet(pTo->v.flags, FL_CLIENT) || !MSImplant_ClientReads(pTo))
			continue;
		MESSAGE_BEGIN(MSG_ONE, s_MsgGhost, NULL, pTo);
		WRITE_BYTE(Effect);
		WRITE_BYTE(idx);
		WRITE_BYTE(On ? 1 : 0);
		WRITE_SHORT(On ? (int)min(30000.0f, max(0.0f, Seconds * 10 + 0.5f)) : 0);
		MESSAGE_END();
	}
}

// The two are on different sides (the top of the file)
static bool Enemies(edict_t *pUser, edict_t *pOther)
{
	int Mode = (int)CVAR_GET_FLOAT(s_Players.name);
	if (Mode <= 0)
		return false;
	if (Mode >= 2)
		return true;
	if (!gpGlobals->teamplay)
		return false;
	char *pA = g_engfuncs.pfnGetInfoKeyBuffer(pUser), *pB = g_engfuncs.pfnGetInfoKeyBuffer(pOther);
	const char *pszA = pA ? g_engfuncs.pfnInfoKeyValue(pA, "team") : "", *pszB = pB ? g_engfuncs.pfnInfoKeyValue(pB, "team") : "";
	return pszA && pszB && *pszA && *pszB && stricmp(pszA, pszB) != 0;
}

static bool Sees(edict_t *pUser, edict_t *pOther)
{
	TraceResult tr;
	UTIL_TraceLine(pUser->v.origin + pUser->v.view_ofs, pOther->v.origin + pOther->v.view_ofs, ignore_monsters, ignore_glass, pUser, &tr);
	return tr.flFraction >= 1.0f;
}

// A victim's rate, as CBasePlayer::GoSlow sets it (both the eased goal and the target the client is told), and back to 1
static void SlowPlayer(edict_t *pEdict, float Rate)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!pReTS || !pReTS->SetSlowMotionGo || !pReTS->SetSlowMotionTarget || !pReTS->GetSlowMotionGo)
		return;
	if (pReTS->GetSlowMotionGo(pEdict) < Rate - 0.001f && s_Slowed[ENTINDEX(pEdict)] == 0)
		return; // something slows him harder (TS's slow pause): left to it
	if (pReTS->GetSlowMotionGo(pEdict) != Rate)
		pReTS->SetSlowMotionGo(pEdict, Rate);
	pReTS->SetSlowMotionTarget(pEdict, Rate);
	if (pReTS->SetSlowBullets)
		pReTS->SetSlowBullets(pEdict, Rate <= SANDE_PAUSE_BULLETS ? 1 : 0);
	s_Slowed[ENTINDEX(pEdict)] = Rate;
	s_SlowedId[ENTINDEX(pEdict)] = GETPLAYERUSERID(pEdict);
}
static void ReleasePlayer(int idx)
{
	float Was = s_Slowed[idx];
	s_Slowed[idx] = 0;
	edict_t *pEdict = PlayerEdict(idx);
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!Was || !pEdict || GETPLAYERUSERID(pEdict) != s_SlowedId[idx] || !pReTS || !pReTS->SetSlowMotionGo || !pReTS->SetSlowMotionTarget || !pReTS->GetSlowMotionGo)
		return;
	if (pReTS->GetSlowMotionScale && pReTS->GetSlowMotionScale(pEdict) != 0)
		return; // his own slow powerup runs: TS's flow keeps him
	if (pReTS->GetSlowMotionTarget && pReTS->GetSlowMotionTarget(pEdict) != Was)
		return; // somebody else's slow since: theirs to end
	pReTS->SetSlowMotionGo(pEdict, 1.0f);
	pReTS->SetSlowMotionTarget(pEdict, 1.0f);
	if (pReTS->SetSlowBullets)
		pReTS->SetSlowBullets(pEdict, 0);
}

static const char *s_Why[] = {"time", "death", "left", "map end", "stopped", "overload"};
enum
{
	END_TIME,
	END_DEATH,
	END_LEFT,
	END_MAP,
	END_STOPPED,
	END_OVERLOAD
};

static void Stop(int idx, int Why)
{
	sande_t &S = s_Sande[idx];
	if (!S.On)
		return;
	S.On = false;
	MSSlow_SetSource(idx, 0);
	SendGhost(idx, S.Effect, false, 0);
	if (Why != END_MAP) // what it slowed is put back now, also a monster that died meanwhile and thinks no more (its gravity, its timers)
		for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
		{
			CBaseEntity *pEnt = MSHost_Entity(i);
			if (pEnt && !INDEXENT(i)->free && pEnt->m_Slow.By == idx)
				MSSlow_Update(pEnt);
		}
	if (Why != END_LEFT && Why != END_MAP)
	{
		SendFx(idx, S.Effect, false, 1, 0);
		CBaseEntity *pEnt = MSHost_Entity(idx);
		if (!S.Passive && Why != END_TIME && pEnt && pEnt->IsPlayer())
			MSImplant_EffectEnded((CBasePlayer *)pEnt, "sandevistan"); // the core's meter stops showing it running
	}
	int Victims = 0;
	for (int v = 1; v < SANDE_MAXP; v++)
		if (s_By[idx][v])
			s_By[idx][v] = false, Victims++;
	SERVER_PRINT(UTIL_VarArgs("msscript: %s of %d ends (%s) after %.1f s, %d players were slowed\n", S.Passive ? "nervous slow" : "sandevistan", idx, s_Why[Why], gpGlobals->time - S.Started, Victims));
	// the players nobody slows any more are back at 1 (Think does it when the map goes on)
	if (Why != END_MAP)
		for (int v = 1; v < SANDE_MAXP; v++)
		{
			if (!s_Slowed[v])
				continue;
			bool Still = false;
			for (int u = 1; u < SANDE_MAXP && !Still; u++)
				Still = s_Sande[u].On && s_By[u][v];
			if (!Still)
				ReleasePlayer(v);
		}
}

static bool Start(int idx, float Seconds, float Rate, msstring &Why, int Effect = MSIMP_FX_SANDEVISTAN, bool Passive = false)
{
	edict_t *pEdict = PlayerEdict(idx);
	if (!pEdict)
	{
		Why = "No such player.";
		return false;
	}
	if (!Alive(pEdict) || MSHost_OutOfPlay(&pEdict->v))
	{
		Why = "The Chrono Core cannot run while you are down.";
		return false;
	}
	if (!MSPlugin_ReTS())
	{
		Why = "The Chrono Core does not work on this server.";
		return false;
	}
	if (s_Sande[idx].On && s_Sande[idx].Passive && !Passive)
		Stop(idx, END_STOPPED); // a key's implant takes over from a trigger's
	if (s_Sande[idx].On)
	{
		Why = "The Chrono Core is already running.";
		return false;
	}
	Seconds = max(0.5f, min(Seconds, SANDE_MAX_SECONDS));
	Rate = max(0.05f, min(Rate, 0.95f));
	sande_t &S = s_Sande[idx];
	S.On = true;
	S.Started = gpGlobals->time;
	S.Ends = gpGlobals->time + Seconds;
	S.Rate = Rate;
	S.UserId = GETPLAYERUSERID(pEdict);
	S.Effect = Effect;
	S.Passive = Passive;
	if (s_Slowed[idx]) // a user is nobody's victim
	{
		for (int u = 1; u < SANDE_MAXP; u++)
			s_By[u][idx] = false;
		ReleasePlayer(idx);
	}
	MSSlow_SetSource(idx, Rate);
	s_NextLook = 0;
	SendFx(idx, Effect, true, Rate, Seconds);
	SendGhost(idx, Effect, true, Seconds);
	SERVER_PRINT(UTIL_VarArgs("msscript: %s of %d (%s) starts: %.1f s, others at %.2f\n", Passive ? "nervous slow" : "sandevistan", idx, STRING(pEdict->v.netname), Seconds, Rate));
	return true;
}

bool MSSandevistan_Use(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, msstring &Why)
{
	if (!pPlayer || !pPlayer->pev)
	{
		Why = "No such player.";
		return false;
	}
	float Seconds = MSImplant_Duration(pKind, Roll); // the same the core's meter counts down
	if (Seconds <= 0)
		Seconds = SANDE_SECONDS;
	return Start(ENTINDEX(pPlayer->edict()), Seconds, SANDE_RATE, Why);
}

void MSSandevistan_MapEnd();

//
// Kerenzikov and the reflex tuner
//
bool MSKerenzikov_Passive(CBasePlayer *pPlayer, const msitemkind_t *pKind, unsigned Roll, int Event)
{
	if (!pKind || !pPlayer || !pPlayer->pev)
		return false;
	msitemkind_t *pK = const_cast<msitemkind_t *>(pKind);
	bool Kere = !stricmp(pK->ImplantEffect.c_str(), "kerenzikov"), Reflex = !stricmp(pK->ImplantEffect.c_str(), "reflextuner");
	if (!Kere && !Reflex)
		return false;
	int idx = ENTINDEX(pPlayer->edict());
	if (idx < 1 || idx >= SANDE_MAXP || Event == MSIMP_PASSIVE_TICK)
		return true;
	trig_t &T = s_Trig[idx];
	edict_t *pEdict = pPlayer->edict();
	if (T.UserId != GETPLAYERUSERID(pEdict))
	{
		memset(&T, 0, sizeof(T));
		T.UserId = GETPLAYERUSERID(pEdict);
	}
	bool On = Event != MSIMP_PASSIVE_OFF;
	float Seconds = MSImplant_Duration(pKind, Roll), Cool = pKind->ImplantCooldown, Load = MSImplant_Load(pKind, Roll);
	if (Kere)
	{
		T.Kere = On;
		T.KereSeconds = Seconds > 0 ? Seconds : KERE_SECONDS;
		T.KereCool = Cool > 0 ? Cool : KERE_COOLDOWN;
		T.KereLoad = Load > 0 ? Load : KERE_LOAD;
	}
	else
	{
		T.Reflex = On;
		T.ReflexSeconds = Seconds > 0 ? Seconds : REFLEX_SECONDS;
		T.ReflexCool = Cool > 0 ? Cool : REFLEX_COOLDOWN;
		T.ReflexLoad = Load > 0 ? Load : REFLEX_LOAD;
	}
	if (On)
	{
		T.LastStunt = pEdict->v.iuser4 & KERE_STUNT_BITS; // what is running now is not a new start
		T.LastHealth = Alive(pEdict) ? pEdict->v.health : 0;
	}
	return true;
}

// Starts a trigger's slow when it is allowed: rested, not locked, not stunned, not alongside another run
static void Trigger(int idx, edict_t *pEdict, trig_t &T, bool Kere)
{
	CBaseEntity *pEnt = MSHost_Entity(idx);
	if (!pEnt || !pEnt->IsPlayer() || gpGlobals->time < T.ReadyAt || s_Sande[idx].On)
		return;
	CBasePlayer *pPlayer = (CBasePlayer *)pEnt;
	if (MSImplant_Locked(pPlayer) || MSImplant_Stunned(pPlayer))
		return;
	msstring Why;
	if (!Start(idx, Kere ? T.KereSeconds : T.ReflexSeconds, Kere ? KERE_RATE : REFLEX_RATE, Why, MSIMP_FX_KERENZIKOV, true))
		return;
	T.ReadyAt = gpGlobals->time + (Kere ? T.KereCool : T.ReflexCool);
	MSEventLog_Notice(pEdict, MSLOG_BLUE, Kere ? "Kerenzikov slows what you see." : "The reflex tuner slows what you see.");
	if (MSImplant_AddLoad(pPlayer, Kere ? T.KereLoad : T.ReflexLoad))
		Stop(idx, END_OVERLOAD); // the load overloaded him
}

// Every frame: the dive's start and the hit that leaves little health
static void LookForTriggers()
{
	for (int i = 1; i <= Slots(); i++)
	{
		trig_t &T = s_Trig[i];
		if (!T.Kere && !T.Reflex)
			continue;
		edict_t *pEdict = PlayerEdict(i);
		if (!pEdict || GETPLAYERUSERID(pEdict) != T.UserId)
		{
			memset(&T, 0, sizeof(T)); // gone: the core tells the new one's implants
			continue;
		}
		bool Up = Alive(pEdict) && !MSHost_OutOfPlay(&pEdict->v);
		int Stunt = Up ? (pEdict->v.iuser4 & KERE_STUNT_BITS) : 0;
		float Health = Up ? pEdict->v.health : 0, Max = pEdict->v.max_health > 0 ? pEdict->v.max_health : 100.0f;
		bool Dive = T.Kere && Up && Stunt && !T.LastStunt;
		bool Hit = T.Reflex && Up && Health < Max * REFLEX_BELOW && T.LastHealth >= Max * REFLEX_BELOW && Health < T.LastHealth;
		T.LastStunt = Stunt;
		T.LastHealth = Health;
		if (Dive)
			Trigger(i, pEdict, T, true);
		else if (Hit)
			Trigger(i, pEdict, T, false);
	}
}

// Every frame (plugin.cpp's StartFrame)
void MSSandevistan_Think()
{
	if (gpGlobals->time < s_LastTime - 1) // a new map's clock, if the map's end was not told
		MSSandevistan_MapEnd();
	s_LastTime = gpGlobals->time;
	LookForTriggers();
	bool Any = false;
	for (int i = 1; i <= Slots(); i++)
	{
		sande_t &S = s_Sande[i];
		if (!S.On)
			continue;
		edict_t *pEdict = PlayerEdict(i);
		if (!pEdict || GETPLAYERUSERID(pEdict) != S.UserId)
			Stop(i, END_LEFT);
		else if (!Alive(pEdict))
			Stop(i, END_DEATH);
		else if (gpGlobals->time >= S.Ends)
			Stop(i, END_TIME);
		else if (MSHost_Entity(i) && MSHost_Entity(i)->IsPlayer() && MSImplant_Stunned((CBasePlayer *)MSHost_Entity(i)))
			Stop(i, END_OVERLOAD); // an overload's stun ends it (implants.md, 8: the neural load)
		else
			Any = true;
	}
	if (!Any || gpGlobals->time < s_NextLook)
		return;
	s_NextLook = gpGlobals->time + SANDE_LOOK;

	// whom each user sees now joins his victims; each victim takes the strongest slow of those who saw him
	for (int u = 1; u <= Slots(); u++)
	{
		if (!s_Sande[u].On)
			continue;
		edict_t *pUser = INDEXENT(u);
		for (int v = 1; v <= Slots(); v++)
		{
			edict_t *pOther = PlayerEdict(v);
			if (v == u || s_By[u][v] || !pOther || s_Sande[v].On || !Alive(pOther) || MSHost_OutOfPlay(&pOther->v))
				continue;
			if (Enemies(pUser, pOther) && Sees(pUser, pOther))
			{
				s_By[u][v] = true;
				SERVER_PRINT(UTIL_VarArgs("msscript: sandevistan of %d slows player %d (%s)\n", u, v, STRING(pOther->v.netname)));
			}
		}
	}
	for (int v = 1; v <= Slots(); v++)
	{
		edict_t *pOther = PlayerEdict(v);
		if (s_SlowedId[v] && (!pOther || GETPLAYERUSERID(pOther) != s_SlowedId[v])) // he left: whoever has the slot now is new
		{
			for (int u = 1; u < SANDE_MAXP; u++)
				s_By[u][v] = false;
			s_Slowed[v] = 0;
			s_SlowedId[v] = 0;
		}
		float Rate = 0;
		for (int u = 1; u <= Slots(); u++)
			if (s_Sande[u].On && s_By[u][v] && (!Rate || s_Sande[u].Rate < Rate))
				Rate = s_Sande[u].Rate;
		if (Rate && pOther && Alive(pOther))
			SlowPlayer(pOther, Rate);
		else if (s_Slowed[v])
			ReleasePlayer(v);
	}
}

// At the map's start (MSImpGhost, while the engine takes registrations) and its end (plugin.cpp's ServerDeactivate)
void MSSandevistan_MapStart()
{
	s_MsgGhost = REG_USER_MSG("MSImpGhost", 5);
}
void MSSandevistan_MapEnd()
{
	for (int i = 1; i < SANDE_MAXP; i++)
	{
		Stop(i, END_MAP);
		MSSlow_SetSource(i, 0);
	}
	memset(s_Slowed, 0, sizeof(s_Slowed)); // the players' slow is reset by their next spawn (reTS's TSInit)
	memset(s_SlowedId, 0, sizeof(s_SlowedId));
	memset(s_By, 0, sizeof(s_By));
	memset(s_Trig, 0, sizeof(s_Trig)); // the core tells every passive again when the next map starts
	s_NextLook = s_LastTime = 0;
}

static int PlayerArg(const char *psz)
{
	int idx = atoi(psz);
	if (idx >= 1 && idx <= Slots() && PlayerEdict(idx))
		return idx;
	for (int i = 1; i <= Slots(); i++)
		if (edict_t *pEdict = PlayerEdict(i))
			if (strstr(STRING(pEdict->v.netname), psz))
				return i;
	return 0;
}

static void Cmd_Sandevistan()
{
	const char *pszArg = CMD_ARGC() > 1 ? CMD_ARGV(1) : "status";
	if (!stricmp(pszArg, "status"))
	{
		SERVER_PRINT(UTIL_VarArgs("msscript_sandevistan: at %.1f s, MSImpGhost %d, players %s\n", gpGlobals->time, s_MsgGhost,
								  CVAR_GET_FLOAT(s_Players.name) >= 2 ? "all enemies (2)" : CVAR_GET_FLOAT(s_Players.name) >= 1 ? "of other teams (1)" : "never (0)"));
		for (int i = 1; i <= Slots(); i++)
		{
			edict_t *pEdict = PlayerEdict(i);
			if (s_Sande[i].On)
				SERVER_PRINT(UTIL_VarArgs("msscript:   %d %s runs it: %.1f s left, others at %.2f\n", i, pEdict ? STRING(pEdict->v.netname) : "?",
										  s_Sande[i].Ends - gpGlobals->time, s_Sande[i].Rate));
			const rets_interface_t *pReTS = MSPlugin_ReTS();
			if (pEdict && pReTS && pReTS->GetSlowMotionGo && pReTS->GetSlowMotionTarget)
				SERVER_PRINT(UTIL_VarArgs("msscript:   player %d %s: rate %.2f (target %.2f)%s\n", i, STRING(pEdict->v.netname), pReTS->GetSlowMotionGo(pEdict),
										  pReTS->GetSlowMotionTarget(pEdict), s_Slowed[i] ? ", slowed by a sandevistan" : ""));
		}
		int n = 0;
		for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
		{
			CBaseEntity *pEnt = MSHost_Entity(i);
			if (!pEnt || INDEXENT(i)->free || !pEnt->m_Slow.Rate)
				continue;
			n++;
			SERVER_PRINT(UTIL_VarArgs("msscript:   #%d %s at rate %.2f, by player %d, framerate %.2f (modifier %.2f)\n", i, pEnt->DisplayName(), pEnt->m_Slow.Rate,
									  pEnt->m_Slow.By, pEnt->pev->framerate, pEnt->IsMSMonster() ? ((CMSMonster *)pEnt)->m_Framerate_Modifier : 1.0f));
		}
		SERVER_PRINT(UTIL_VarArgs("msscript:   %d slowed entities\n", n));
		return;
	}
	if (!stricmp(pszArg, "stop"))
	{
		int idx = CMD_ARGC() > 2 ? PlayerArg(CMD_ARGV(2)) : 0;
		if (!idx || !s_Sande[idx].On)
			SERVER_PRINT("msscript_sandevistan: that player does not run it\n");
		else
			Stop(idx, END_STOPPED);
		return;
	}
	int idx = PlayerArg(pszArg);
	if (!idx)
	{
		SERVER_PRINT("usage: msscript_sandevistan <player> [seconds] [rate] | stop <player> | status\n");
		return;
	}
	float Seconds = CMD_ARGC() > 2 ? (float)atof(CMD_ARGV(2)) : SANDE_SECONDS;
	float Rate = CMD_ARGC() > 3 ? (float)atof(CMD_ARGV(3)) : SANDE_RATE;
	msstring Why;
	if (!Start(idx, Seconds, Rate, Why))
		SERVER_PRINT(UTIL_VarArgs("msscript_sandevistan: refused, %s\n", Why.c_str()));
	else
		SERVER_PRINT(UTIL_VarArgs("msscript_sandevistan: player %d, %.1f s, others at %.2f\n", idx, s_Sande[idx].Ends - gpGlobals->time, s_Sande[idx].Rate));
}

// Once, as the plugin attaches
void MSSandevistan_Register()
{
	CVAR_REGISTER(&s_Players);
	REG_SVR_COMMAND("msscript_sandevistan", Cmd_Sandevistan);
}
