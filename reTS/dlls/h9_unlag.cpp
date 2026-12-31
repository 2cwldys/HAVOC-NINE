// ---- H9 Strategy: a person's round against those who are not players ----------------------------------------------------------------------------
// The engine's lag compensation (sv_unlag) moves the players back to where the shooter saw them, and only them. An AI soldier is drawn a tenth of a
// second and the shooter's ping behind the server's: 25 units and more at a run, past the 16 of half a body. common/h9_unlag.h is the reckoning; it
// goes for the other players too. What was sent is noted where it is sent, in AddToFullPack.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "studio.h"
#include "usercmd.h"
#include "ts_weapon_info.h" // TS_StrategyToolsHere
#include "h9_unlag.h"
#include "h9_meleelag.h"
#include "../common/h9_unlag.h"

#include <stdlib.h>
#include <string.h>

static cvar_t st_unlag = {"st_unlag", "1", FCVAR_SERVER};            // Strategy: a person's rounds meet whom he aimed at where he saw him (soldiers, vehicles, players); 0: the engine's, players alone
static cvar_t st_unlag_max = {"st_unlag_max", "0.4", FCVAR_SERVER};  // the most that is made up for so, seconds

namespace
{
const int TRACKS = 384, EDICTS = 8192;
h9unlag::Track s_track[TRACKS];
int s_ent[TRACKS];     // whose
int s_serial[TRACKS];
short s_of[EDICTS];    // an entity's track + 1
int s_n;
float s_clock;         // the engine's, at the start of the last frame; 0: none yet
float s_packet;        // and in the packets of this frame: the engine adds the frame before it sends them
struct Said
{
	float moment, news, lerp; // his last command's: what his picture showed, how old its packet was, his ex_interp
} s_said[129];

// A Strategy map, or blows that go by the players' pictures (h9_melee_unlag)
bool Here()
{
	return (st_unlag.value != 0 && TS_StrategyToolsHere()) || H9MeleeLag_Here();
}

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

// A new frame of the engine's, at `now`.
void Clock(float now)
{
	const float was = s_clock, guessed = s_packet;
	s_clock = now;
	const float frame = s_clock > was && s_clock - was < 0.25f ? s_clock - was : 0.01f;
	s_packet = s_clock + frame;
	for (int t = s_n - 1; t >= 0; t--)
	{
		const edict_t* e = ENT(0) + s_ent[t];
		h9unlag::Track& r = s_track[t];
		if (!Tracked(e) || e->serialnumber != s_serial[t] || s_clock - r.seen > 2 || s_clock < r.seen - 1)
		{
			Forget(t);
			continue;
		}
		// the packets of the frame before had this clock: put right what was taken for it
		if (r.seen == guessed && r.n > 0)
		{
			r.seen = s_clock;
			h9unlag::Key& k = r.Last();
			if (k.t == k.sent && k.sent == guessed)
				k.t = s_clock;
			if (k.sent == guessed)
				k.sent = s_clock;
		}
	}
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

// The engine's clock at the start of a frame. gpGlobals->time will not do in StartFrame: where the bots' plugin has moved a bot before the game's turn,
// it is a frame ahead (the bot's command leaves its own time there). An entity's think that is long due gets the clock itself.
class CH9UnlagClock : public CBaseEntity
{
public:
	int ObjectCaps() override { return FCAP_DONT_SAVE; }
	void Spawn() override
	{
		pev->solid = SOLID_NOT;
		pev->movetype = MOVETYPE_NONE;
		SetThink(&CH9UnlagClock::Tick);
		pev->nextthink = 0.001f;
	}
	void EXPORT Tick()
	{
		pev->nextthink = 0.001f;
		Clock(gpGlobals->time);
	}
};
LINK_ENTITY_TO_CLASS(h9_unlag_clock, CH9UnlagClock);

void H9Unlag_Init()
{
	CVAR_REGISTER(&st_unlag);
	CVAR_REGISTER(&st_unlag_max);
}

void H9Unlag_Frame()
{
	static EHANDLE s_hClock;
	CBaseEntity* clock = s_hClock;
	if (clock && !FClassnameIs(clock->pev, "h9_unlag_clock"))
		clock = nullptr;
	if (!Here())
	{
		while (s_n > 0)
			Forget(s_n - 1);
		s_clock = 0;
		if (clock)
			UTIL_Remove(clock);
		s_hClock = nullptr;
		return;
	}
	if (!clock)
	{
		s_clock = 0;
		s_hClock = CBaseEntity::Create("h9_unlag_clock", g_vecZero, g_vecZero, nullptr);
	}
}

// AddToFullPack: `viewer`'s packet has `e` at this place, with this animtime
void H9Unlag_Sent(const edict_t* viewer, const edict_t* e, int index, const float* origin, const float* angles, float animtime)
{
	if (s_clock == 0 || index < 1 || index >= EDICTS || !Here() || !Tracked(e))
		return;
	int t = s_of[index] - 1;
	if (t >= 0 && s_serial[t] != e->serialnumber)
		Forget(t), t = -1;
	if (t < 0)
	{
		if (s_n >= TRACKS)
			return;
		t = s_n++;
		s_track[t].n = s_track[t].head = 0;
		s_track[t].seen = 0;
		s_ent[t] = index;
		s_serial[t] = e->serialnumber;
		s_of[index] = t + 1;
	}
	const int who = ENTINDEX(const_cast<edict_t*>(viewer)) & (h9unlag::kViewers - 1);
	if (s_track[t].n > 0 && s_track[t].seen == s_packet)
	{
		h9unlag::Tell(s_track[t], s_packet, who); // another's packet of this frame had it
		return;
	}
	h9unlag::Record(s_track[t], s_packet, e->v.movetype == MOVETYPE_NONE ? s_packet : animtime, origin, angles, who);
}

void H9Unlag_CmdStart(CBasePlayer* p, const usercmd_s* cmd)
{
	Said& said = s_said[p->entindex() & 127];
	said.moment = cmd->impact_position[1];
	said.news = h9unlag::NewsOfCmd(cmd->impact_position[2]);
	said.lerp = cmd->lerp_msec * 0.001f;
}

float H9Unlag_Said(CBasePlayer* p) { return s_said[p->entindex() & 127].moment; }
float H9Unlag_Clock(bool packet) { return packet && s_clock != 0 ? s_packet : s_clock; }

H9Unlag::H9Unlag(CBasePlayer* shooter, const Vector& src, const Vector& end, bool blow)
{
	if (s_n == 0 || s_clock == 0 || !shooter || (shooter->pev->flags & FL_FAKECLIENT) != 0 ||
		!(blow ? H9MeleeLag_Here() : st_unlag.value != 0 && TS_StrategyToolsHere()))
		return;
	Vector dir = end - src;
	const float length = dir.Length();
	if (length < 1)
		return;
	dir = dir * (1.0f / length);
	const Said& said = s_said[shooter->entindex() & 127];
	const float cap = blow ? H9MeleeLag_Most() : V_max(0.0f, st_unlag_max.value);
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
		Vector origin, angles;
		if (!h9unlag::Shown(s_track[t], drawn, s_clock - ago, s_clock - ago - said.news, said.lerp, origin, angles, shooter->entindex() & (h9unlag::kViewers - 1)))
			continue;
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
