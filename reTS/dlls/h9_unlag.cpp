// ---- H9 Strategy: a person's round against those who are not players ----------------------------------------------------------------------------
// The engine's lag compensation (sv_unlag) moves the players back to where the shooter saw them, and only them. An AI soldier is drawn a tenth of a
// second and the shooter's ping behind the server's: 25 units and more at a run, past the 16 of half a body. And it goes by the ping alone, which
// leaves out the frames a shot waits in both machines. common/h9_unlag.h is the reckoning; it goes for the other players too.
// The clock is the server's as it stood at StartFrame, for the players' own run beside it.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "studio.h"
#include "usercmd.h"
#include "ts_weapon_info.h" // TS_StrategyToolsHere
#include "h9_unlag.h"
#include "../common/h9_unlag.h"

#include <stdlib.h>
#include <string.h>

static cvar_t st_unlag = {"st_unlag", "1", FCVAR_SERVER};            // Strategy: a person's rounds meet whom he aimed at where he saw him (soldiers, vehicles, players); 0: the engine's, players alone
static cvar_t st_unlag_max = {"st_unlag_max", "0.5", FCVAR_SERVER};  // the most that is made up for so, seconds

namespace
{
const int TRACKS = 384, EDICTS = 8192;
h9unlag::Track s_track[TRACKS];
int s_ent[TRACKS];     // whose
int s_serial[TRACKS];
short s_of[EDICTS];    // an entity's track + 1
int s_n;
float s_clock;         // the server's, at the last StartFrame
struct Said
{
	float moment, lerp; // his last command's: what his picture showed, his cl_interp
} s_said[129];

bool Tracked(const edict_t* e)
{
	if (e->free || e->v.solid == SOLID_NOT || 0 == e->v.modelindex)
		return false;
	if ((e->v.flags & FL_CLIENT) != 0)
		return e->v.deadflag == DEAD_NO;
	if ((e->v.flags & FL_MONSTER) != 0)
		return e->v.movetype != MOVETYPE_NONE; // (a sentry or a tower's gun stands where it stands)
	return e->v.movetype == MOVETYPE_NONE && e->v.takedamage != DAMAGE_NO && strncmp(STRING(e->v.classname), "h9_veh_", 7) == 0;
}

void Forget(int i)
{
	s_of[s_ent[i]] = 0;
	s_n--;
	if (i == s_n)
		return;
	s_track[i] = s_track[s_n];
	s_ent[i] = s_ent[s_n];
	s_serial[i] = s_serial[s_n];
	s_of[s_ent[i]] = i + 1;
}

// Whether it is drawn gliding from step to step: StudioSetUpTransform does it for a stepping thing that flies or whose sequence has a way of its own.
h9unlag::Drawn DrawnAs(edict_t* e)
{
	if ((e->v.flags & FL_CLIENT) != 0)
		return h9unlag::PLAYER;
	if (e->v.movetype == MOVETYPE_NONE)
		return h9unlag::VEHICLE;
	if (e->v.movetype != MOVETYPE_STEP)
		return h9unlag::STANDS;
	if ((e->v.flags & FL_FLY) != 0)
		return h9unlag::GLIDES;
	const studiohdr_t* h = (const studiohdr_t*)GET_MODEL_PTR(e);
	if (!h || e->v.sequence < 0 || e->v.sequence >= h->numseq)
		return h9unlag::STANDS;
	const mstudioseqdesc_t* q = (const mstudioseqdesc_t*)((const byte*)h + h->seqindex) + e->v.sequence;
	return (q->motiontype & STUDIO_LX) != 0 ? h9unlag::GLIDES : h9unlag::STANDS;
}
}

void H9Unlag_Init()
{
	CVAR_REGISTER(&st_unlag);
	CVAR_REGISTER(&st_unlag_max);
}

void H9Unlag_Frame()
{
	if (st_unlag.value == 0 || !TS_StrategyToolsHere())
	{
		while (s_n > 0)
			Forget(s_n - 1);
		return;
	}
	// what is read here went out at the end of the frame before, whose clock the packets carried (measured: with this frame's a vehicle stood a frame
	// behind its picture)
	const float when = s_clock > 0 && gpGlobals->time > s_clock && gpGlobals->time - s_clock < 0.25f ? s_clock : gpGlobals->time;
	s_clock = gpGlobals->time;
	const int most = V_min(gpGlobals->maxEntities, EDICTS);
	edict_t* world = ENT(0);
	for (int i = 1; i < most; i++)
	{
		edict_t* e = world + i;
		if (!Tracked(e))
			continue;
		int t = s_of[i] - 1;
		if (t >= 0 && s_serial[t] != e->serialnumber)
			Forget(t), t = -1;
		if (t < 0)
		{
			if (s_n >= TRACKS)
				continue;
			t = s_n++;
			s_track[t].n = s_track[t].head = 0;
			s_ent[t] = i;
			s_serial[t] = e->serialnumber;
			s_of[i] = t + 1;
		}
		// a step is drawn from the moment its owner thought (animtime), which was a frame ago
		const float step = e->v.movetype == MOVETYPE_STEP && when - e->v.animtime < 0.05f && when > e->v.animtime ? e->v.animtime : when;
		h9unlag::Record(s_track[t], when, step, e->v.origin, e->v.angles);
	}
	for (int t = s_n - 1; t >= 0; t--)
		if (s_track[t].seen != when)
			Forget(t);
}

void H9Unlag_CmdStart(CBasePlayer* p, const usercmd_s* cmd)
{
	Said& said = s_said[p->entindex() & 127];
	said.moment = cmd->impact_position[1];
	said.lerp = cmd->lerp_msec * 0.001f;
}

H9Unlag::H9Unlag(CBasePlayer* shooter, const Vector& src, const Vector& end)
{
	if (s_n == 0 || st_unlag.value == 0 || !shooter || (shooter->pev->flags & FL_FAKECLIENT) != 0 || !TS_StrategyToolsHere())
		return;
	Vector dir = end - src;
	const float length = dir.Length();
	if (length < 1)
		return;
	dir = dir * (1.0f / length);
	const Said& said = s_said[shooter->entindex() & 127];
	const float cap = V_max(0.0f, st_unlag_max.value);
	float ago = 0;
	if (!h9unlag::Ago(said.moment, s_clock, cap, ago))
	{
		// a client that does not say it: his ping
		int ping = 0, loss = 0;
		g_engfuncs.pfnGetPlayerStats(shooter->edict(), &ping, &loss);
		ago = V_min(cap, ping * 0.001f + 0.05f);
	}
	for (int t = 0; t < s_n && m_n < MOST; t++)
	{
		edict_t* e = ENT(0) + s_ent[t];
		if (!Tracked(e) || e->serialnumber != s_serial[t] || e->v.deadflag != DEAD_NO || e == shooter->pev->groundentity || e == shooter->edict())
			continue;
		const Vector half = (e->v.maxs - e->v.mins) * 0.5f, mid = (e->v.maxs + e->v.mins) * 0.5f;
		const float radius = half.Length() + 48.0f; // (hitboxes reach past the box)
		const h9unlag::Drawn drawn = DrawnAs(e);
		const float then = s_clock - ago - h9unlag::Late(drawn, said.lerp);
		Vector origin, angles;
		if (!h9unlag::At(s_track[t], then, drawn == h9unlag::STANDS, origin, angles))
			continue;
		if (drawn == h9unlag::PLAYER)
			angles = e->v.angles; // (which way a player's body turns is the game's to know)
		if ((origin - e->v.origin).Length() < 0.5f && (angles - e->v.angles).Length() < 0.5f)
			continue;
		// on the round's way then, or on it now and not then
		if (!h9unlag::Near(src, dir, length, origin + mid, radius) && !h9unlag::Near(src, dir, length, e->v.origin + mid, radius))
			continue;
		Moved& m = m_moved[m_n++];
		m.e = e;
		m.origin = e->v.origin;
		m.angles = e->v.angles;
		e->v.angles = angles;
		UTIL_SetOrigin(&e->v, origin);
	}
}

H9Unlag::~H9Unlag()
{
	for (int i = 0; i < m_n; i++)
	{
		m_moved[i].e->v.angles = m_moved[i].angles;
		UTIL_SetOrigin(&m_moved[i].e->v, m_moved[i].origin);
	}
}
