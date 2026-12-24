/***
 *
 *	HAVOC 9: whoever is being healed has a column of light and red crosses about him (h9_healfx 1). Whatever healed him, a healing room, a
 *	medic, a potion or a plugin, it is seen by his health going up; the game's own client draws it (cl_dll/h9_healfx.cpp).
 *
 ***/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "gamerules.h"
#include "ts_gun.h"
#include "h9_instance.h"
#define H9UINFO_SERVER
#include "h9_uinfo.h"

bool TS_StrategyToolsHere(); // a Strategy map: its medpack has an effect of its own (h9_medpack_fx.cpp)

static cvar_t h9_healfx = {"h9_healfx", "1", FCVAR_SERVER};

static const float kLeast = 2.0f;	 // health within a second: less is an armour's slow recovery, and no healing
static const float kAgain = 0.5f;	 // told this often while it goes on; the effect lasts a little longer
static const float kFar = 2500.0f;

struct Mend
{
	float health; // as his last frame left it; below 0: not known (dead, just back)
	float sum, since;
	float again;
};
static Mend s_mend[MAX_PLAYERS + 1];
static int s_msg;

void H9Heal_Init() { CVAR_REGISTER(&h9_healfx); }
void H9Heal_Messages() { s_msg = REG_USER_MSG("H9Heal", 1); }

void H9Heal_MapStart()
{
	for (Mend& m : s_mend)
		m = {-1.0f, 0.0f, 0.0f, 0.0f};
}

static void Tell(CBasePlayer* p, int index)
{
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_PLAYERS; i++)
	{
		CBaseEntity* to = UTIL_PlayerByIndex(i);
		if (to == nullptr || (to->pev->flags & (FL_FAKECLIENT | FL_PROXY)) != 0)
			continue;
		// a message a game does not know would end an original client's connection: only one that says it is HAVOC 9's
		const char* knows = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(to->edict()), "_h9gore");
		if (knows == nullptr || knows[0] == 0 || H9Instance_Apart(to->pev, p->pev))
			continue;
		if (to != p)
		{
			Vector eye = to->pev->origin + to->pev->view_ofs;
			if ((eye - p->pev->origin).Length() > kFar || !ENGINE_CHECK_VISIBILITY(p->edict(), ENGINE_SET_PVS(eye)))
				continue;
		}
		MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, s_msg, nullptr, to->edict());
		WRITE_BYTE(index);
		MESSAGE_END();
	}
}

// Once a frame, after everything that could have healed him
void H9Heal_PostThink(CBasePlayer* p)
{
	const int i = p->entindex();
	if (i < 1 || i > MAX_PLAYERS)
		return;
	Mend& m = s_mend[i];
	const float now = gpGlobals->time, health = p->pev->health;
	if (!p->IsAlive() || p->pev->iuser1 != 0)
	{
		m.health = -1.0f;
		return;
	}
	const float rise = m.health < 0.0f ? 0.0f : health - m.health;
	m.health = health;
	if (now - m.since > 1.0f || now < m.since)
	{
		m.since = now;
		m.sum = 0.0f;
	}
	if (rise <= 0.0f)
		return;
	m.sum += rise;
	if (m.sum < kLeast || now < m.again || h9_healfx.value == 0.0f || s_msg == 0 || TS_StrategyToolsHere())
		return;
	m.again = now + kAgain;
	if ((p->pev->effects & EF_NODRAW) == 0)
		Tell(p, i);
}
