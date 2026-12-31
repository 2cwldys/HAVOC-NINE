// ---- H9: katana, knife, punch and kick between people with a ping ------------------------------------------------------------------------------
// common/h9_meleelag.h says why. Where the striker's blow goes is his picture's matter (h9_unlag.cpp); whether it is stopped is the other's. A blow
// nothing has stopped yet is kept here, one for each player it is meant for, and looked at again with each of his commands.

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_gun.h"
#include "ts_gamerules.h"
#include "h9_blade_srv.h"
#include "h9_instance.h"
#include "h9_unlag.h"
#include "h9_meleelag.h"
#include "../common/h9_meleelag.h"

static cvar_t h9_melee_unlag = {"h9_melee_unlag", "1", FCVAR_SERVER};          // 1: in the Duel mode blows meet, and are stopped, as the players' screens showed it; 2: on every map; 0: as the server has it
static cvar_t h9_melee_unlag_max = {"h9_melee_unlag_max", "0.3", FCVAR_SERVER}; // the longest a blow waits for the one it is meant for, seconds

namespace
{
struct Kept
{
	bool on;
	bool behind;  // the striker has a blow to take himself first: this one is looked at when he has
	H9Blow blow;
	TraceResult tr;
	EHANDLE by;
	h9blade::State cut; // the katana's, as it landed
	float landed;       // the clock of the packet that shows it
	float since;        // gpGlobals->time
} s_kept[129];
bool s_in;     // a kept blow does what it does
bool s_duel;   // the Duel mode is on

CTSGun* GunOf(CBasePlayer* p) { return p->IsAlive() ? GetPlayerTSGun(p) : nullptr; }

bool Far(const CBasePlayer* p) { return (p->pev->flags & FL_FAKECLIENT) == 0; }

// Both still there, and at it
CBasePlayer* Striker(Kept& k, CBasePlayer* to)
{
	CBaseEntity* e = k.by;
	CBasePlayer* by = e != nullptr && e->IsPlayer() ? (CBasePlayer*)e : nullptr;
	if (by == nullptr || !by->IsAlive() || !to->IsAlive() || to->pev->takedamage == DAMAGE_NO || by->pev->groupinfo != to->pev->groupinfo)
		return nullptr;
	if (H9Blade_InDuelMode(to) && (H9Blade_Rests(to) || H9Blade_Rests(by))) // the duel is over
		return nullptr;
	return (k.blow.kind == H9Blow::KATANA || k.blow.kind == H9Blow::KNIFE) && GunOf(by) == nullptr ? nullptr : by;
}

// The guard, the cut or the block of the one it is meant for, by his command of now
bool Stopped(Kept& k, CBasePlayer* by, CBasePlayer* to, float lead)
{
	const bool katana = k.blow.kind == H9Blow::KATANA || (k.blow.kind == H9Blow::LUNGE && k.blow.lunge == 2);
	const bool knife = k.blow.kind == H9Blow::KNIFE || (k.blow.kind == H9Blow::LUNGE && k.blow.lunge == 1);
	if (!katana && !knife)
		return to->m_flKungFuBlock > 0.0f && VictimKungfuHold(by, to, k.blow.dmg, &k.tr);
	H9Blade_Late(&k.cut, lead);
	const float bar = by->m_flMeleeBar;
	if (k.blow.kind == H9Blow::KATANA && H9Blade_Here())
		by->m_flMeleeBar = V_min(100.0f, bar + H9Blade_Price(by, k.cut.charged)); // it paid as one that landed; one that is stopped has its own price
	const bool held = katana ? VictimKatanaHold(by, to, k.blow.dmg) : VictimKnifeHold(by, to, k.blow.dmg);
	H9Blade_Late(nullptr, 0.0f);
	if (!held)
		by->m_flMeleeBar = bar;
	return held;
}

void Strike(Kept& k, CBasePlayer* by, CBasePlayer* to, float lead)
{
	k.on = false;
	s_in = true;
	H9Blade_Late(&k.cut, lead); // (a knife held up against a katana takes its share still)
	switch (k.blow.kind)
	{
	case H9Blow::KATANA: GunOf(by)->KatanaHits(to, k.blow.dmg, k.tr, k.blow.dir); break;
	case H9Blow::KNIFE: GunOf(by)->KnifeHits(to, k.blow.dmg, k.tr, k.blow.dir); break;
	case H9Blow::FIST: by->CloseCombatHits(to, k.blow.dmg, k.tr, k.blow.dir, k.blow.disarm, k.blow.knock, k.blow.speed); break;
	case H9Blow::LUNGE: H9Lunge_Hits(by, to, k.blow, k.tr); break;
	}
	H9Blade_Late(nullptr, 0.0f);
	s_in = false;
}

float LeadOf(CBasePlayer* p, float landed)
{
	float lead;
	if (h9meleelag::Lead(H9Unlag_Said(p), landed, lead))
		return lead;
	int ping = 0, loss = 0;
	g_engfuncs.pfnGetPlayerStats(p->edict(), &ping, &loss);
	return h9meleelag::LeadByPing(H9Unlag_Clock(), landed, ping * 0.001f);
}

// `now`: it waits no longer, for he strikes himself
void Look(CBasePlayer* to, bool now)
{
	Kept& k = s_kept[to->entindex()];
	if (!k.on || k.behind)
		return;
	CBasePlayer* by = Striker(k, to);
	if (by == nullptr)
	{
		k.on = false;
		return;
	}
	const float lead = LeadOf(to, k.landed);
	const auto v = Far(to) ? h9meleelag::Judge(lead, gpGlobals->time - k.since, h9_melee_unlag_max.value) : h9meleelag::LANDS;
	if (v == h9meleelag::MAY_STOP && Stopped(k, by, to, lead))
		k.on = false;
	else if (v == h9meleelag::LANDS || now)
		Strike(k, by, to, lead);
}
}

void H9MeleeLag_Init()
{
	CVAR_REGISTER(&h9_melee_unlag);
	CVAR_REGISTER(&h9_melee_unlag_max);
}

void H9MeleeLag_MapStart()
{
	for (Kept& k : s_kept)
		k.on = false;
	s_in = s_duel = false;
}

bool H9MeleeLag_Here()
{
	return h9_melee_unlag.value >= 2.0f || (h9_melee_unlag.value > 0.0f && s_duel);
}

float H9MeleeLag_Most() { return V_max(0.0f, h9_melee_unlag_max.value); }

float H9MeleeLag_Lead(CBasePlayer* p)
{
	const float now = H9Unlag_Clock(true);
	return now == 0.0f || !H9MeleeLag_Here() || !Far(p) ? 0.0f : V_min(V_max(LeadOf(p, now), 0.0f), H9MeleeLag_Most());
}

void H9MeleeLag_Frame()
{
	s_duel = false;
	for (int i = 1; i <= gpGlobals->maxClients && i < 129; i++)
	{
		CBasePlayer* p = (CBasePlayer*)UTIL_PlayerByIndex(i);
		if (p == nullptr)
		{
			s_kept[i].on = false;
			continue;
		}
		s_duel = s_duel || H9Blade_InDuelMode(p);
		Kept& k = s_kept[i];
		// he sends nothing, or too late: it waits no longer
		if (k.on && gpGlobals->time - k.since >= V_max(0.0f, h9_melee_unlag_max.value) + (k.behind ? 0.1f : 0.0f))
		{
			k.behind = false;
			H9Instance_Acts(p->edict());
			Look(p, true);
			H9Instance_Acts(nullptr);
		}
		else if (k.on && gpGlobals->time < k.since)
			k.on = false;
	}
}

void H9MeleeLag_CmdEnd(CBasePlayer* p)
{
	const int me = p->entindex();
	if (me < 1 || me > 128)
		return;
	Kept* mine = nullptr; // his own blow of this command, which waits for the one he has to take
	for (Kept& k : s_kept)
		if (k.on && k.behind && (CBaseEntity*)k.by == p)
			mine = &k;
	Look(p, mine != nullptr);
	if (mine != nullptr)
	{
		mine->behind = false;
		CBasePlayer* to = (CBasePlayer*)UTIL_PlayerByIndex((int)(mine - s_kept));
		if (to == nullptr || !p->IsAlive())
			mine->on = false; // he fell first
		else if (!Far(to))
			Look(to, true);
	}
}

bool H9MeleeLag_Waits(CBasePlayer* by, CBaseEntity* e, const H9Blow& blow, const TraceResult& tr)
{
	if (s_in || !H9MeleeLag_Here() || H9Unlag_Clock() == 0.0f || h9_melee_unlag_max.value <= 0.0f || !e->IsPlayer() || e == by)
		return false;
	CBasePlayer* to = (CBasePlayer*)e;
	const bool behind = s_kept[by->entindex()].on; // whoever struck first is first
	if (!Far(to) && !behind)
		return false;
	Kept& k = s_kept[to->entindex()];
	if (k.on) // the blow before this one waits no longer
	{
		k.behind = false;
		Look(to, true);
		if (!to->IsAlive())
			return true;
	}
	k.on = true;
	k.behind = behind;
	k.blow = blow;
	k.tr = tr;
	k.by = by;
	const CTSGun* g = GetPlayerTSGun(by);
	k.cut = g != nullptr ? g->Blade() : h9blade::Fresh();
	k.landed = H9Unlag_Clock(true);
	k.since = gpGlobals->time;
	return true;
}
