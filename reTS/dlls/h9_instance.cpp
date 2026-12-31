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
static Vector s_stands[MAX_PLAYERS + 1]; // where each player really is: while a command runs the engine has the others where its player saw them (sv_unlag)

static void Stands(const edict_t* e)
{
	const int i = ENTINDEX(const_cast<edict_t*>(e));
	if (i >= 1 && i <= MAX_PLAYERS)
		s_stands[i] = e->v.origin;
}

// StartFrame: nobody's command runs
void H9Instance_Frame()
{
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_PLAYERS; i++)
	{
		const edict_t* e = INDEXENT(i);
		if (e != nullptr && 0 == e->free)
			Stands(e);
	}
}

// The two stand in each other, by where they really are. Side by side, or one on the other's head, is not in each other
static bool Inside(const edict_t* e, const edict_t* player)
{
	const Vector d = s_stands[ENTINDEX(const_cast<edict_t*>(e))] - player->v.origin;
	for (int i = 0; i < 3; i++)
		if (d[i] + e->v.mins[i] > player->v.maxs[i] - 0.1f || d[i] + e->v.maxs[i] < player->v.mins[i] + 0.1f)
			return false;
	return true;
}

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
	if (player == nullptr && s_player != nullptr) // his command is over
		Stands(s_player);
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
	if (player->v.iuser1 != 0) // he looks on: PM_SpectatorMove follows only who is solid
	{
		s_passes[me] = false;
		// and only who is within 256 units: beyond that the engine leaves him out of the movement's list. A fighter put back on his mark, or a
		// chase begun from the free camera, left the watcher standing where he was
		const int whom = s_group != 0 && player->v.iuser1 != OBS_ROAMING ? player->v.iuser2 : 0;
		edict_t* e = whom >= 1 && whom <= gpGlobals->maxClients ? INDEXENT(whom) : nullptr;
		if (e != nullptr && 0 == e->free && e->v.solid != SOLID_NOT && (e->v.origin - player->v.origin).Length() > 200.0f)
			UTIL_SetOrigin(const_cast<entvars_t*>(&player->v), e->v.origin);
		return;
	}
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
		if (!s_passes[me] && !Inside(e, player))
			continue;
		s_solid[i] = e->v.solid;
		e->v.solid = SOLID_NOT;
	}
}

bool H9Instance_Passes(const edict_t* player)
{
	return player->v.groupinfo != 0 && player->v.iuser1 == 0 && s_passes[ENTINDEX(const_cast<edict_t*>(player))];
}

// The doors that are open, by whom: the instances' bits, and those who are alone one by one
struct Door
{
	int ent, groups; // 0: none; the bits, ~0 everybody's
	bool alone[MAX_PLAYERS + 1];
	Vector origin, angles; // shut
};
static Door s_doors[32];

static Door* DoorOf(const edict_t* e)
{
	const int n = ENTINDEX(const_cast<edict_t*>(e));
	for (Door& d : s_doors)
		if (d.ent == n && n != 0)
			return &d;
	return nullptr;
}

void H9Instance_Opens(const entvars_t* door, CBaseEntity* who)
{
	Door* d = DoorOf(door->pContainingEntity);
	const int group = who != nullptr ? who->pev->groupinfo : 0;
	if (d == nullptr)
	{
		if (group == 0 || door->velocity != g_vecZero || door->avelocity != g_vecZero) // everybody's, as a door is
			return;
		for (Door& free : s_doors)
			if (free.ent == 0)
				d = &free;
		if (d == nullptr)
			return;
		*d = Door();
		d->ent = ENTINDEX(door->pContainingEntity);
		d->origin = door->origin;
		d->angles = door->angles;
	}
	if (group == 0)
		d->groups = ~0;
	else if (group != H9INST_ALONE)
		d->groups |= group;
	else if (who->IsPlayer())
		d->alone[ENTINDEX(who->pev->pContainingEntity)] = true;
}

void H9Instance_Shut(const entvars_t* door)
{
	if (Door* d = DoorOf(door->pContainingEntity))
		d->ent = 0;
}

static bool ShutFor(const Door& d, const edict_t* who)
{
	const int g = who->v.groupinfo;
	return g != 0 && d.groups != ~0 && (g & d.groups & ~H9INST_ALONE) == 0 && !((g & H9INST_ALONE) != 0 && d.alone[ENTINDEX(const_cast<edict_t*>(who))]);
}

bool H9Instance_DoorFor(const edict_t* door, const edict_t* who, float* origin, float* angles)
{
	const Door* d = door->v.solid == SOLID_BSP && who->v.groupinfo != 0 ? DoorOf(door) : nullptr;
	if (d == nullptr || !ShutFor(*d, who))
		return false;
	d->origin.CopyToArray(origin);
	d->angles.CopyToArray(angles);
	return true;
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
	const Door* door = ent != nullptr && 0 == ent->free && ent->v.solid == SOLID_BSP && (flags & (SND_STOP | SND_SPAWNING)) == 0 ? DoorOf(ent) : nullptr;
	if (door != nullptr && door->groups != ~0)
	{
		const Vector at = (ent->v.absmin + ent->v.absmax) * 0.5f;
		for (int i = 1; i <= gpGlobals->maxClients; i++)
		{
			edict_t* e = INDEXENT(i);
			if (e != nullptr && 0 == e->free && e->pvPrivateData != nullptr && (e->v.flags & FL_FAKECLIENT) == 0 && !ShutFor(*door, e))
				g_engfuncs.pfnBuildSoundMsg(ent, channel, sample, volume, attenuation, flags, pitch, MSG_ONE, SVC_NOP, at, e);
		}
		return;
	}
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
		// he starts with the free camera, a little behind and above the one he picked and looking at him; the jump key goes on to the chases and
		// the first person view, which follow m_hObserverTarget
		p->pev->iuser1 = OBS_NONE; // or Observer_SetMode leaves it as it is
		p->Observer_SetMode(OBS_ROAMING);
		UTIL_MakeVectors(Vector(0, other->pev->v_angle.y, 0));
		TraceResult tr;
		const Vector eye = other->pev->origin + Vector(0, 0, 28);
		UTIL_TraceLine(eye, eye - gpGlobals->v_forward * 130.0f + gpGlobals->v_right * 50.0f + Vector(0, 0, 40), ignore_monsters, p->edict(), &tr);
		const Vector at = eye + (tr.vecEndPos - eye) * 0.85f;
		UTIL_SetOrigin(p->pev, at);
		Vector look = UTIL_VecToAngles(eye - at);
		look.x = -look.x;
		look.z = 0;
		p->pev->v_angle = p->pev->angles = look;
		p->pev->fixangle = 1;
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
	memset(s_doors, 0, sizeof(s_doors));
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
