// ---- H9 Strategy: the parachute, the server's side (h9_parachute.h; docs\STRATEGY.txt 8.24) -----------------------------------------------
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "UserMessages.h"
#include "ts_weapon_info.h" // TS_StrategyToolsHere
#include "h9_vehicle.h"     // H9Veh_Rides
#include "h9_parachute.h"
#include "../pm_shared/h9_parachute.h"

using namespace h9para;

static cvar_t st_parachute = {"st_parachute", "1", FCVAR_SERVER};                 // Strategy: who falls from high up can open a parachute; 0 not
static cvar_t st_parachute_height = {"st_parachute_height", "400", FCVAR_SERVER}; // units over the ground it still opens at
static cvar_t st_parachute_speed = {"st_parachute_speed", "200", FCVAR_SERVER};   // units a second it falls at

static const int kMost = 128; // players
static const char* const kOpenSound = "h9/strategy/para_open.wav";
static int s_msg = 0;
static bool s_sound = false;

static Chute s_chute[kMost + 1];
static int s_key[kMost + 1];
static bool s_told[kMost + 1];
static float s_again[kMost + 1];

void H9Para_Init()
{
	CVAR_REGISTER(&st_parachute);
	CVAR_REGISTER(&st_parachute_height);
	CVAR_REGISTER(&st_parachute_speed);
}

void H9Para_Messages() { s_msg = REG_USER_MSG("H9Para", 2); }

void H9Para_Precache()
{
	for (int i = 0; i <= kMost; i++)
	{
		s_chute[i] = Chute();
		s_key[i] = 0;
		s_told[i] = false;
		s_again[i] = 0;
	}
	PRECACHE_MODEL("models/h9/strategy/st_parachute.mdl");
	int length = 0;
	byte* f = LOAD_FILE_FOR_ME("sound/h9/strategy/para_open.wav", &length);
	s_sound = f != nullptr;
	if (f)
	{
		FREE_FILE(f);
		PRECACHE_SOUND(kOpenSound);
	}
}

// True when there is no floor within `need` units under his feet. Only asked while he falls.
static bool HighUp(CBasePlayer* p, float need)
{
	const Vector from = p->pev->origin + Vector(0, 0, p->pev->mins.z + 1);
	TraceResult tr;
	UTIL_TraceLine(from, from - Vector(0, 0, need), dont_ignore_monsters, p->edict(), &tr);
	return tr.flFraction >= 1.0f && 0 == tr.fStartSolid;
}

void H9Para_PreThink(CBasePlayer* p)
{
	const int i = p->entindex();
	if (i < 1 || i > kMost || (!TS_StrategyToolsHere() && s_key[i] == 0))
		return;
	entvars_t* pev = p->pev;
	Now n = {};
	n.time = gpGlobals->time;
	n.seated = H9Veh_Rides(p);
	n.can = TS_StrategyToolsHere() && st_parachute.value != 0 && p->IsAlive() && pev->iuser1 == 0 && pev->movetype == MOVETYPE_WALK && (pev->flags & FL_FROZEN) == 0;
	n.air = (pev->flags & FL_ONGROUND) == 0 && pev->waterlevel < 1 && !p->IsOnLadder();
	n.down = -pev->velocity.z;
	n.space = (pev->button & IN_JUMP) != 0;
	n.bot = (pev->flags & FL_FAKECLIENT) != 0;
	Chute& c = s_chute[i];
	n.high = n.can && n.air && !c.open && n.down >= kFalling && HighUp(p, fmaxf(st_parachute_height.value, 100.0f));
	const int key = KeyValue(c.Step(n), st_parachute_speed.value);
	if (key != s_key[i])
	{
		char text[16];
		snprintf(text, sizeof(text), "%d", key);
		g_engfuncs.pfnSetPhysicsKeyValue(p->edict(), kKey, text);
		s_key[i] = key;
	}
	// told to the games: when it changes, and once a second while it is open (someone may have come into sight)
	if (c.open == s_told[i] && !(c.open && n.time >= s_again[i]))
		return;
	const bool news = c.open != s_told[i];
	if (news && c.open && s_sound)
		EMIT_SOUND(p->edict(), CHAN_STATIC, kOpenSound, 1.0f, 0.6f);
	if (s_msg)
	{
		MESSAGE_BEGIN(news ? MSG_ALL : MSG_PVS, s_msg, pev->origin);
		WRITE_BYTE(i);
		WRITE_BYTE(c.open ? 1 : 0);
		MESSAGE_END();
	}
	s_told[i] = c.open;
	s_again[i] = n.time + 1.0f;
}

float H9Para_Spread(CBasePlayer* p)
{
	const int i = p->entindex();
	return i >= 1 && i <= kMost && s_chute[i].open ? kSpread : 1.0f;
}
