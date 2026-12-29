// ---- H9 Strategy: the infantry's movement, the server's side (h9_soldier.h; docs\STRATEGY.txt 10.6) ----------------------------------------
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_stunt.h"
#include "ts_weapon_info.h" // TS_StrategyToolsHere
#include "ts_gun.h"
#include "ts_animation.h"
#include "h9_vehicle.h" // H9Veh_Rides
#include "h9_soldier.h"
#include "../common/h9_soldier.h"

using namespace h9move;

static cvar_t st_move = {"st_move", "1", FCVAR_SERVER};                  // Strategy: 1 the infantry's own movement, 0 TS's with all its stunts
static cvar_t st_move_run = {"st_move_run", "260", FCVAR_SERVER};        // units a second of a man of class speed 1.00
static cvar_t st_move_sprint = {"st_move_sprint", "365", FCVAR_SERVER};  // the same, sprinting
static cvar_t st_move_stamina = {"st_move_stamina", "7", FCVAR_SERVER};  // seconds a full breath lasts; 0: nobody sprints
static cvar_t st_move_rest = {"st_move_rest", "8", FCVAR_SERVER};        // seconds until all of it is back
static cvar_t st_move_crawl = {"st_move_crawl", "60", FCVAR_SERVER};     // units a second, lying
static cvar_t st_move_pause = {"st_move_pause", "1.2", FCVAR_SERVER};    // seconds from getting up until he can lie down again
static cvar_t st_move_crouch = {"st_move_crouch", "0.75", FCVAR_SERVER}; // times an army gun's cone and kick, crouched and still
static cvar_t st_move_prone = {"st_move_prone", "0.55", FCVAR_SERVER};   // the same, lying

static const int kMost = 128; // players

struct Man
{
	Tune tune;
	char key[64];
	bool alive, lies;
	float fell, landed; // how fast he last fell, and when he came down hard
	char grip[32];
};
static Man s_man[kMost + 1];

void H9Soldier_Init()
{
	CVAR_REGISTER(&st_move);
	CVAR_REGISTER(&st_move_run);
	CVAR_REGISTER(&st_move_sprint);
	CVAR_REGISTER(&st_move_stamina);
	CVAR_REGISTER(&st_move_rest);
	CVAR_REGISTER(&st_move_crawl);
	CVAR_REGISTER(&st_move_pause);
	CVAR_REGISTER(&st_move_crouch);
	CVAR_REGISTER(&st_move_prone);
}

static Man* Of(CBasePlayer* p)
{
	const int i = p ? p->entindex() : 0;
	return i >= 1 && i <= kMost ? &s_man[i] : nullptr;
}

static Tune Wanted(CBasePlayer* p)
{
	Tune t;
	t.on = TS_StrategyToolsHere() && st_move.value != 0;
	if (!t.on || p->pev->fuser4 != 0.0f) // a Mech's pilot (the mark in fuser4) keeps its speed and its superjump
		return t;
	t.run = fmaxf(st_move_run.value, 50.0f);
	t.sprint = st_move_sprint.value;
	t.tire = st_move_stamina.value;
	t.rest = st_move_rest.value;
	t.crawl = st_move_crawl.value;
	t.pause = st_move_pause.value;
	t.crouched = st_move_crouch.value;
	t.lying = st_move_prone.value;
	return t;
}

// Up at once: dead, in a vehicle, in a Mech, or st_move was turned off.
static void Clear(CBasePlayer* p, Man& m)
{
	entvars_t* pev = p->pev;
	if ((pev->iuser4 & LYING) == LYING)
	{
		pev->iuser4 &= ~LYING;
		pev->flags |= FL_DUCKING; // the low hull: PM_Duck stands him up where there is room
		p->m_TSAnim.H9Fresh();
	}
	pev->iuser4 &= ~SPRINT;
	pev->fuser2 = pev->fuser3 = 0;
	m.lies = false;
}

void H9Soldier_PreThink(CBasePlayer* p)
{
	Man* m = Of(p);
	if (!m)
		return;
	const Tune t = Wanted(p);
	char key[64];
	Write(t, key, sizeof(key));
	// the key is asked for and not remembered: another player's slot, a new map and a new connection all begin without it
	const char* has = g_engfuncs.pfnGetPhysicsKeyValue(p->edict(), kKey);
	if (!t.on && !m->tune.on && (!has || !has[0]))
		return;
	if (!has || 0 != strcmp(has, key))
		g_engfuncs.pfnSetPhysicsKeyValue(p->edict(), kKey, key);
	if ((p->pev->flags & FL_ONGROUND) == 0)
		m->fell = -p->pev->velocity.z;
	else
	{
		if (m->fell >= PLAYER_FALL_PUNCH_THRESHHOLD)
			m->landed = gpGlobals->time;
		m->fell = 0;
	}
	const bool was = m->tune.OnFoot();
	m->tune = Read(key);
	entvars_t* pev = p->pev;
	const bool alive = p->IsAlive() && pev->iuser1 == 0;
	if (alive != m->alive || (was && !m->tune.OnFoot()) || (alive && H9Veh_Rides(p)))
	{
		m->alive = alive;
		if (alive || !was)
			Clear(p, *m);
	}
	if (!alive || !m->tune.OnFoot())
		return;

	if ((pev->iuser4 & SPRINT) != 0)
	{
		p->m_TSAnim.m_flAimTimer = 0; // the gun is down, as others see him
		CTSGun* gun = GetPlayerTSGun(p);
		if (gun && pev->fov != 0)
			gun->Unzoom();
	}

	if ((pev->iuser4 & LYING) == TSSTUNT_SLIDE)
		pev->iuser4 &= ~TSSTUNT_SLIDE; // a kick's landing took the other half away: he gets up with it
	const bool lies = (pev->iuser4 & LYING) == LYING;
	if (lies != m->lies)
	{
		m->lies = lies;
		p->m_TSAnim.H9Fresh();
		m->grip[0] = 0;
		if (lies)
		{
			p->m_TSStunt.m_bDirForward = false; // on his front, whichever way he went down
			EMIT_SOUND_DYN(p->edict(), CHAN_BODY, "player/land.wav", 0.5f, 0.8f, 0, 95 + RANDOM_LONG(0, 0x1f));
		}
	}
	if (lies && !p->IsOnLadder())
	{
		if (0 != strncmp(m->grip, p->m_szAnimExtention, sizeof(m->grip) - 1))
		{
			strncpy(m->grip, p->m_szAnimExtention, sizeof(m->grip) - 1); // another weapon in his hands
			m->grip[sizeof(m->grip) - 1] = 0;
			p->m_TSAnim.H9Fresh();
		}
		p->m_TSAnim.Animate(p, TSA_SLIDE);
	}
}

bool H9Soldier_NoStunts(CBasePlayer* p)
{
	const Man* m = Of(p);
	return m && m->tune.on;
}

bool H9Soldier_MayRoll(CBasePlayer* p, float& next)
{
	const Man* m = Of(p);
	if (!m || !m->tune.on)
		return true;
	if ((p->pev->flags & FL_ONGROUND) != 0)
		return gpGlobals->time >= m->landed && gpGlobals->time - m->landed < 0.5f;
	if (m->fell >= PLAYER_FALL_PUNCH_THRESHHOLD)
		next = gpGlobals->time + 0.3f; // the first of the two taps, just before he touches down
	return false;
}

bool H9Soldier_Lies(CBasePlayer* p)
{
	const Man* m = Of(p);
	return m && m->tune.OnFoot() && (p->pev->iuser4 & LYING) == LYING;
}

bool H9Soldier_HandsBusy(CBasePlayer* p)
{
	const Man* m = Of(p);
	return m && HandsBusy(m->tune, p->pev->iuser4, p->pev->fuser3);
}

float H9Soldier_Steady(CBasePlayer* p)
{
	const Man* m = Of(p);
	return m ? Steady(m->tune, (p->pev->flags & FL_DUCKING) != 0, p->pev->iuser4, p->pev->velocity.Length2D()) : 1.0f;
}
