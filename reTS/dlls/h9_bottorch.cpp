/***
 *
 *	HAVOC 9, Strategy: a bot that builds or repairs does it with the Sapper's Torch in its hands, turned to its work, and has the weapon it
 *	held before back when it is done (h9_bot_torch 1). How much a bot builds, and who may, is the plugins' as before (st_build_work,
 *	st_vehicle_repair, st_sentry_torch): after each stroke that counts they say "h9_bot_work <bot> <entity>", and here is what is seen of it.
 *	A bot takes its gun at once when it wants to shoot, is hurt or has an enemy before it, and leaves the torch alone for a while then.
 *
 ***/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "gamerules.h"
#include "usercmd.h"
#include "ts_gun.h"

static cvar_t h9_bot_torch = {"h9_bot_torch", "1", FCVAR_SERVER};

static const float kStays = 1.2f;	 // seconds the torch stays out after the last word of the plugins (they say it twice a second at the least)
static const float kPeace = 4.0f;	 // and it stays away after a fight
static const float kLook = 0.4f;	 // between two looks for an enemy
static const float kFar = 1400.0f;	 // an enemy nearer than this and in sight ends it
static const float kTurn = 300.0f;	 // degrees a second

struct Work
{
	EHANDLE at;
	float until, peace, look, stroke, health;
	int before; // the weapon it held
	bool out;	// the torch is in its hands by us
	Vector eyes;
};
static Work s_work[MAX_PLAYERS + 1];

void H9BotTorch_MapStart()
{
	for (Work& w : s_work)
		w = Work{};
}

static bool Bot(CBasePlayer* p)
{
	return (p->pev->flags & FL_FAKECLIENT) != 0 && p->IsAlive() && p->pev->iuser1 == 0 && p->pev->deadflag == DEAD_NO;
}

// h9_bot_work <bot> <entity>: a stroke of its counted
static void CmdWork()
{
	const int i = CMD_ARGC() > 2 ? atoi(CMD_ARGV(1)) : 0, e = CMD_ARGC() > 2 ? atoi(CMD_ARGV(2)) : 0;
	if (i < 1 || i > gpGlobals->maxClients || i > MAX_PLAYERS || e <= gpGlobals->maxClients || e >= gpGlobals->maxEntities)
		return;
	CBasePlayer* p = (CBasePlayer*)UTIL_PlayerByIndex(i);
	edict_t* what = INDEXENT(e);
	if (h9_bot_torch.value == 0.0f || p == nullptr || !Bot(p) || FNullEnt(what) || !TS_StrategyToolsHere())
		return;
	Work& w = s_work[i];
	if (gpGlobals->time < w.peace)
		return;
	w.at = CBaseEntity::Instance(what);
	w.until = gpGlobals->time + kStays;
}

static bool EnemyBefore(CBasePlayer* p)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer* o = (CBasePlayer*)UTIL_PlayerByIndex(i);
		if (o == nullptr || o == p || !o->IsAlive() || o->pev->iuser1 != 0 || (o->pev->effects & EF_NODRAW) != 0 || (o->pev->rendermode != kRenderNormal && o->pev->renderamt < 100.0f))
			continue;
		if ((o->pev->origin - p->pev->origin).Length() < kFar && g_pGameRules->PlayerRelationship(p, o) != GR_TEAMMATE && p->FVisible(o))
			return true;
	}
	return false;
}

// Where the flame goes: the point of the work's box nearest its eyes, no higher than they are.
static Vector Spot(CBasePlayer* p, entvars_t* what)
{
	const Vector eye = p->EyePosition();
	Vector at;
	for (int k = 0; k < 3; k++)
		at[k] = V_min(V_max(eye[k], what->absmin[k] + 2.0f), what->absmax[k] - 2.0f);
	at.z = V_min(at.z, eye.z - 14.0f);
	if ((at - eye).Length2D() < 6.0f) // it stands in it: a frame lets people through
		at = Vector((what->absmin.x + what->absmax.x) * 0.5f, (what->absmin.y + what->absmax.y) * 0.5f, at.z);
	return at;
}

static void PutAway(CTSGun* gun, Work& w)
{
	w.out = false;
	if (gun == nullptr || gun->m_weaponType != TSW_SAPPERSTORCH)
		return; // it has something else out by now
	if (w.before != TSW_SAPPERSTORCH && (w.before == TSW_MELEE || gun->IsOwned(w.before)))
		gun->SelectWeapon(w.before);
	else
		gun->GetBetterWeapon(TSW_SAPPERSTORCH);
}

// A bot's command before it is carried out (CmdStart). RCBot changes its weapon with an empty one that names the weapon.
void H9BotTorch_CmdStart(CBasePlayer* p, usercmd_s* cmd)
{
	const int me = p->entindex();
	if ((p->pev->flags & FL_FAKECLIENT) == 0 || me < 1 || me > MAX_PLAYERS)
		return;
	Work& w = s_work[me];
	if (w.until <= 0.0f && !w.out)
		return;
	CTSGun* gun = GetPlayerTSGun(p);
	const float now = gpGlobals->time;
	if (gun == nullptr || !Bot(p))
	{
		w = Work{};
		return;
	}
	const bool hurt = w.out && p->pev->health < w.health;
	bool fights = hurt || (cmd->buttons & IN_ATTACK) != 0 || (cmd->msec == 0 && cmd->weaponselect != 0);
	if (!fights && now >= w.look)
	{
		w.look = now + kLook;
		fights = EnemyBefore(p);
	}
	w.health = p->pev->health;
	if (fights)
		w.peace = now + kPeace;
	CBaseEntity* what = w.at;
	if (fights || what == nullptr || now >= w.until || h9_bot_torch.value == 0.0f)
	{
		w.until = 0.0f;
		if (w.out)
			PutAway(gun, w);
		return;
	}
	if (cmd->msec == 0)
		return;
	if (gun->m_weaponType != TSW_SAPPERSTORCH)
	{
		if (w.out) // it was taken out of its hands
		{
			w = Work{};
			w.peace = now + kPeace;
			return;
		}
		const int has = gun->m_weaponType;
		const bool blade = has == TSW_KATANA || has == TSW_KNIFE || has == TSW_SEALKNIFE;
		if (!gun->IsOwned(TSW_SAPPERSTORCH) || gun->m_fInReload || has == TSW_M61 || (blade && gun->Blade().phase != h9blade::PHASE_IDLE))
			return; // it loads, or has a grenade or a cut on its way: first that
		w.before = gun->m_weaponType;
		gun->TorchForBot();
		if (gun->m_weaponType != TSW_SAPPERSTORCH)
			return;
		w.stroke = now + 0.7f; // once it is up
		w.eyes = p->pev->v_angle;
	}
	w.out = true;

	const float dt = cmd->msec * 0.001f;
	const Vector want = UTIL_VecToAngles(Spot(p, what->pev) - p->EyePosition());
	const float was = cmd->viewangles.y;
	const float yaw = UTIL_AngleDiff(want.y, w.eyes.y), pitch = UTIL_AngleDiff(-want.x, w.eyes.x);
	w.eyes.y = UTIL_AngleMod(w.eyes.y + V_min(V_max(yaw, -kTurn * dt), kTurn * dt));
	w.eyes.x = V_min(V_max(w.eyes.x + V_min(V_max(pitch, -kTurn * dt), kTurn * dt), -80.0f), 80.0f);
	w.eyes.z = 0.0f;
	cmd->viewangles = w.eyes;
	p->pev->fixangle = 0;
	// it goes where RCBot has it go, whichever way it looks
	const float turned = (was - w.eyes.y) * ((float)M_PI / 180.0f), f = cmd->forwardmove, s = cmd->sidemove;
	cmd->forwardmove = f * cosf(turned) + s * sinf(turned);
	cmd->sidemove = s * cosf(turned) - f * sinf(turned);
	cmd->buttons &= ~(IN_ATTACK2 | IN_RELOAD | IN_CANCEL | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT);

	if (now >= w.stroke && fabs(yaw) < 25.0f)
	{
		w.stroke = now + TS_STWORK_TORCH_RATE;
		p->pev->v_angle = w.eyes;
		gun->StrategyToolUse(); // the flame, the sparks and the hiss; no attack button, which would say to the plugins that it fights
	}
}

void H9BotTorch_Init()
{
	CVAR_REGISTER(&h9_bot_torch);
	g_engfuncs.pfnAddServerCommand("h9_bot_work", CmdWork);
}
