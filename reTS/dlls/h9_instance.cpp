// ---- instances: players of one map who neither see, touch nor hear each other -------------------------------------------------------------
// The engine has groups for this: two entities whose pev->groupinfo have no bit in common do not collide, do not stop each other's traces
// and movement, do not get each other's weapon events, and are not sent to each other (AddToFullPack). 0 is everybody's. What a plugin gives
// the players (src/ts_duel.sma) is carried to the rest here:
//   - a plain sound goes out to all who are near, whatever its group: the engine passes no entity on. Here it goes out with its entity;
//   - a footstep is the engine's own too (PM_PlaySound), and he who walks hears his from his own game: it goes to the others of his group;
//   - sparks, blood and marks on walls are messages from a place: here they go out in the name of whoever's command, think or touch it is;
//   - what is made meanwhile (a katana that falls, a limb) is of his group as well.
// While nobody has a group every call goes straight on to the engine.
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "h9_instance.h"
#include "h9_blade.h"
#include "pm_defs.h"
#include "ts_player.h"
#include "ts_gamerules.h"
#include "ts_powerup.h"
#include "pm_shared.h" // OBS_*

#define SVC_NOP 1

static void (*s_MessageBegin)(int, int, const float*, edict_t*);
static void (*s_EmitSound)(edict_t*, int, const char*, float, float, int, int);
static edict_t* (*s_CreateNamed)(int);
static edict_t* (*s_Create)();

static int s_group; // of whoever acts now, 0 for nobody's
static edict_t* s_player; // whose command runs
static bool s_passes[MAX_PLAYERS + 1];
static int s_solid[MAX_PLAYERS + 1]; // the others' solid, while the command of one who passes through them runs
static bool s_through;

bool H9Instance_Apart(const entvars_t* a, const entvars_t* b)
{
	return a != b && a->groupinfo != 0 && b->groupinfo != 0 && (a->groupinfo & b->groupinfo & ~H9INST_ALONE) == 0;
}

H9Actor::H9Actor(const edict_t* who) : m_before(s_group), m_player(s_player)
{
	if (who == nullptr || who->v.groupinfo == 0)
		return;
	s_group = who->v.groupinfo;
	if ((who->v.flags & FL_CLIENT) != 0)
		s_player = const_cast<edict_t*>(who);
}

H9Actor::~H9Actor()
{
	s_group = m_before;
	s_player = m_player;
}

void H9Instance_Acts(const edict_t* player)
{
	s_group = player != nullptr ? player->v.groupinfo : 0;
	s_player = const_cast<edict_t*>(player);

	// Who fights no duel is in nobody's way, and nobody in his: the others are not solid while his command runs
	for (int i = 1; s_through && i <= gpGlobals->maxClients; i++)
	{
		edict_t* e = s_solid[i] != SOLID_NOT ? INDEXENT(i) : nullptr;
		if (e != nullptr && 0 == e->free && e->v.solid == SOLID_NOT && e->v.deadflag == DEAD_NO && e->v.iuser1 == 0)
			e->v.solid = s_solid[i];
		s_solid[i] = SOLID_NOT;
	}
	s_through = false;
	if (player == nullptr)
		return;
	const int me = ENTINDEX(const_cast<edict_t*>(player));
	const char* rests = s_group != 0 ? g_engfuncs.pfnGetPhysicsKeyValue(player, H9BLADE_REST_KEY) : nullptr;
	s_passes[me] = rests != nullptr && (rests[0] == '1' || rests[0] == '2');
	if (s_group == 0)
		return;
	s_through = true;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t* e = i != me ? INDEXENT(i) : nullptr;
		if (e == nullptr || 0 != e->free || e->v.solid == SOLID_NOT || (e->v.groupinfo & s_group) == 0)
			continue;
		// and where the instances put two on one spot, they can walk out of each other
		if (!s_passes[me] && (fabs(e->v.origin.x - player->v.origin.x) >= 32.0f || fabs(e->v.origin.y - player->v.origin.y) >= 32.0f ||
			fabs(e->v.origin.z - player->v.origin.z) >= 72.0f))
			continue;
		s_solid[i] = e->v.solid;
		e->v.solid = SOLID_NOT;
	}
}

bool H9Instance_Passes(const edict_t* player)
{
	return player->v.groupinfo != 0 && s_passes[ENTINDEX(const_cast<edict_t*>(player))];
}

// A player of the group. Never another entity: AMX Mod X takes a message's entity for a player's
static edict_t* OneOf(int group)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t* e = INDEXENT(i);
		if (e != nullptr && 0 == e->free && e->pvPrivateData != nullptr && (e->v.groupinfo & group) != 0)
			return e;
	}
	return nullptr;
}

static void MessageBegin(int dest, int type, const float* origin, edict_t* ed)
{
	if (s_group != 0 && ed == nullptr &&
		(dest == MSG_PVS || dest == MSG_PAS || dest == MSG_PVS_R || dest == MSG_PAS_R || (dest == MSG_BROADCAST && type == SVC_TEMPENTITY)))
	{
		if (s_group != H9INST_ALONE)
			ed = OneOf(s_group);
		else if (s_player != nullptr)
		{
			ed = s_player;
			dest = dest == MSG_PVS_R || dest == MSG_PAS_R ? MSG_ONE : MSG_ONE_UNRELIABLE;
		}
	}
	s_MessageBegin(dest, type, origin, ed);
}

static void EmitSound(edict_t* ent, int channel, const char* sample, float volume, float attenuation, int flags, int pitch)
{
	edict_t* to = nullptr;
	if (ent != nullptr && 0 == ent->free && ent->v.groupinfo != 0 && (flags & (SND_STOP | SND_SPAWNING)) == 0)
	{
		if (ent->v.groupinfo != H9INST_ALONE)
			to = OneOf(ent->v.groupinfo);
		else if ((ent->v.flags & FL_CLIENT) != 0)
			to = ent;
		else // what one who is alone holds or dropped: his to hear, nobody else's
		{
			to = ent->v.owner != nullptr && (ent->v.owner->v.flags & FL_CLIENT) != 0 ? ent->v.owner : (s_group == H9INST_ALONE ? s_player : nullptr);
			if (to == nullptr)
				return;
		}
	}
	if (to == nullptr)
	{
		s_EmitSound(ent, channel, sample, volume, attenuation, flags, pitch);
		return;
	}
	Vector at = ent->v.origin + (ent->v.mins + ent->v.maxs) * 0.5;
	if (at == g_vecZero)
		at.z = 1; // the engine takes 0 0 0 for no place
	// SVC_NOP: BuildSoundMsg writes the sound command itself behind it
	g_engfuncs.pfnBuildSoundMsg(ent, channel, sample, volume, attenuation, flags, pitch, ent->v.groupinfo == H9INST_ALONE ? MSG_ONE : (channel == CHAN_STATIC ? MSG_ALL : MSG_PAS_R), SVC_NOP, at, to);
}

static edict_t* CreateNamed(int name)
{
	edict_t* e = s_CreateNamed(name);
	if (e != nullptr && s_group != 0)
		e->v.groupinfo = s_group;
	return e;
}

static edict_t* Create()
{
	edict_t* e = s_Create();
	if (e != nullptr && s_group != 0)
		e->v.groupinfo = s_group;
	return e;
}

void H9Instance_Init()
{
	s_MessageBegin = g_engfuncs.pfnMessageBegin;
	s_EmitSound = g_engfuncs.pfnEmitSound;
	s_CreateNamed = g_engfuncs.pfnCreateNamedEntity;
	s_Create = g_engfuncs.pfnCreateEntity;
	g_engfuncs.pfnMessageBegin = MessageBegin;
	g_engfuncs.pfnEmitSound = EmitSound;
	g_engfuncs.pfnCreateNamedEntity = CreateNamed;
	g_engfuncs.pfnCreateEntity = Create;
}

// What src/ts_duel.sma asks for with "h9_duel":
//   watch <player> <player>   the first looks on at the other's duel, as a spectator who sees that instance alone
//   back <player>             he plays again
//   kungfu <player> <0|1>     The Specialists' kung fu powerup, there or gone
static bool s_watches[MAX_PLAYERS + 1];

bool H9Instance_Watches(const entvars_t* who)
{
	return s_watches[ENTINDEX(who->pContainingEntity)];
}

static CBasePlayer* Argument(int n)
{
	const int i = atoi(CMD_ARGV(n));
	return i >= 1 && i <= gpGlobals->maxClients ? (CBasePlayer*)UTIL_PlayerByIndex(i) : nullptr;
}

static void Command()
{
	CBasePlayer* p = Argument(2);
	if (p == nullptr)
		return;
	const int me = p->entindex();
	const char* what = CMD_ARGV(1);
	if (0 == strcmp(what, "watch"))
	{
		CBasePlayer* other = Argument(3);
		if (other == nullptr || other == p || !other->IsAlive())
			return;
		s_watches[me] = true;
		if (p->pev->iuser1 == 0)
			p->TSEnterSpectate(true);
		p->pev->groupinfo = other->pev->groupinfo;
		p->m_hObserverTarget = other;
		p->pev->iuser1 = OBS_ROAMING; // or Observer_SetMode leaves a chase as it is
		p->Observer_SetMode(OBS_CHASE_FREE);
		UTIL_SetOrigin(p->pev, other->pev->origin);
	}
	else if (0 == strcmp(what, "back"))
	{
		s_watches[me] = false;
		if (p->pev->iuser1 == 0)
			return;
		p->m_flTSRespawnTime = 0;
		p->StopObserver();
		p->pev->impulse = 0;
	}
	else if (0 == strcmp(what, "kungfu") && p->IsAlive())
	{
		if ((atoi(CMD_ARGV(3)) != 0) == (p->m_iKungFu != 0))
			return;
		if (p->m_iKungFu == 0)
			PlayerAddPowerUp(p, TS_PWUP_KUNGFU, nullptr);
		else
		{
			extern int gmsgTSPowerUp;
			p->m_iKungFu = 0;
			MESSAGE_BEGIN(MSG_ONE, gmsgTSPowerUp, nullptr, p->pev);
			WRITE_SHORT(0x8000 | TS_PWUP_KUNGFU); // the figure goes too
			WRITE_BYTE(0);
			MESSAGE_END();
		}
	}
}

void H9Instance_Leave(int player)
{
	if (player >= 1 && player <= MAX_PLAYERS)
		s_watches[player] = false;
}

void H9Instance_Commands()
{
	g_engfuncs.pfnAddServerCommand("h9_duel", Command);
}

static int s_walker;

static void Step(int channel, const char* sample, float volume, float attenuation, int flags, int pitch)
{
	edict_t* me = INDEXENT(s_walker);
	Vector at = me->v.origin;
	if (at == g_vecZero)
		at.z = 1;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t* e = INDEXENT(i);
		if (i == s_walker || e == nullptr || 0 != e->free || e->pvPrivateData == nullptr || (e->v.flags & FL_FAKECLIENT) != 0 ||
			H9Instance_Apart(&e->v, &me->v) || (e->v.origin - at).Length() > 2000)
			continue;
		g_engfuncs.pfnBuildSoundMsg(me, channel, sample, volume, attenuation, flags, pitch, MSG_ONE, SVC_NOP, at, e);
	}
}

H9Steps::H9Steps(playermove_s* pm, bool server) : m_pm(nullptr), m_was(nullptr)
{
	if (!server || INDEXENT(pm->player_index + 1)->v.groupinfo == 0)
		return;
	s_walker = pm->player_index + 1;
	m_pm = pm;
	m_was = pm->PM_PlaySound;
	pm->PM_PlaySound = Step;
}

H9Steps::~H9Steps()
{
	if (m_pm != nullptr)
		m_pm->PM_PlaySound = m_was;
}
