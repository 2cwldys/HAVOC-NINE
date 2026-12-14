// msscript: TS's slow motion, for the monsters and what they throw.
//
// A player's slow motion or slow pause slows every other player in sight to one rate (reTS, CBasePlayer::SlowMotionFlow).
// A monster is no player to TS, so that rate is applied here: to the animation (which the walk and the blows follow), and
// to a flight, where velocity goes with the rate and gravity with its square, so the curve stays the same. As with the
// players, whoever was seen stays slowed until that slow motion ends; of two, the stronger counts. The map's own slow
// motion, which has no player behind it, reaches every monster.
// A plugin's own slow of others (MSSlow_SetSource: the Sandevistan, plugin/sandevistan.cpp) counts as that player's slow motion here,
// whatever msscript_slowmonsters says. A change of rate also stretches the entity's script timers (CScript::StretchTimers), and a
// timer set while slowed waits longer (CScript::TimerRate), so a slowed monster's attacks keep pace with its animation.
#include "MSDLLHeaders.h"
#include "slowmo.h"
#include "Script.h"

static slowread_f s_pfnRead; // the plugin's, from reTS's interface; the harness has its own
void MSSlow_SetReader(slowread_f pfnRead) { s_pfnRead = pfnRead; }

#define SLOW_READ_INTERVAL 0.1f // how often the players are asked
#define SLOW_LOOK_INTERVAL 0.25f // how often one monster is looked for

static float s_Rate[129]; // by player (TS takes up to 128): the rate he slows others to, 0 when he does not
static float s_Source[129]; // by player: a plugin's slow of others (MSSlow_SetSource), 0: none
static float s_MapRate;		  // the map's, 0 when there is none
static bool s_Any;
static float s_Next; // when the players are read again

void MSSlow_SetSource(int Player, float Rate)
{
	if (Player < 1 || Player >= ARRAYSIZE(s_Source))
		return;
	s_Source[Player] = (Rate > 0 && Rate < 1) ? Rate : 0;
	s_Next = 0; // read at the next think
}
float MSSlow_Source(int Player) { return (Player >= 1 && Player < ARRAYSIZE(s_Source)) ? s_Source[Player] : 0; }

static void ReadPlayers()
{
	if (gpGlobals->time < s_Next && gpGlobals->time > s_Next - 1) // (a new map's clock)
		return;
	s_Next = gpGlobals->time + SLOW_READ_INTERVAL;
	bool On = s_pfnRead && CVAR_GET_FLOAT("msscript_slowmonsters") != 0;
	float Suffered = 0;
	s_Any = false;
	s_MapRate = 0;
	for (int i = 1; i <= gpGlobals->maxClients && i < ARRAYSIZE(s_Rate); i++)
	{
		s_Rate[i] = 0;
		edict_t *pPlayer = INDEXENT(i);
		if (!pPlayer || pPlayer->free || !(pPlayer->v.flags & FL_CLIENT))
			continue;
		float Others = 0, Own = 0;
		if (On)
			s_pfnRead(pPlayer, Others, Own);
		if (s_Source[i] && (!(Others > 0 && Others < 1) || s_Source[i] < Others))
			Others = s_Source[i]; // of his two, the stronger
		if (Others > 0 && Others < 1)
		{
			s_Rate[i] = Others;
			s_Any = true;
		}
		else if (Own > 0 && Own < 1)
			Suffered = Own;
	}
	if (!s_Any && Suffered) // a player is slowed and no player does it
		s_MapRate = Suffered;
}

static bool Sees(edict_t *pPlayer, CBaseEntity *pEnt)
{
	TraceResult tr;
	Vector Eye = pPlayer->v.origin + pPlayer->v.view_ofs;
	UTIL_TraceLine(Eye, pEnt->pev->origin + Vector(0, 0, pEnt->pev->maxs.z * 0.75f), ignore_monsters, ignore_glass, pPlayer, &tr);
	if (tr.flFraction >= 1.0f)
		return true;
	UTIL_TraceLine(Eye, pEnt->pev->origin + Vector(0, 0, 4), ignore_monsters, ignore_glass, pPlayer, &tr);
	return tr.flFraction >= 1.0f;
}

float MSSlow_Rate(const CBaseEntity *pEnt) { return pEnt->m_Slow.Rate ? pEnt->m_Slow.Rate : 1.0f; }

float MSSlow_Update(CBaseEntity *pEnt)
{
	ReadPlayers();
	slowmo_t &S = pEnt->m_Slow;
	if (!s_Any && !s_MapRate && !S.Rate)
		return 1.0f;

	float Rate = s_MapRate ? s_MapRate : 1.0f;
	if (S.By && !s_Rate[S.By])
		S.By = 0; // his slow motion has ended
	if (s_Any && (gpGlobals->time >= S.NextLook || S.NextLook > gpGlobals->time + 1))
	{
		S.NextLook = gpGlobals->time + SLOW_LOOK_INTERVAL;
		for (int i = 1; i <= gpGlobals->maxClients && i < ARRAYSIZE(s_Rate); i++)
			if (s_Rate[i] && i != S.By && (!S.By || s_Rate[i] < s_Rate[S.By]) && Sees(INDEXENT(i), pEnt))
				S.By = i;
	}
	if (S.By)
		Rate = min(Rate, s_Rate[S.By]);

	float Was = MSSlow_Rate(pEnt);
	if (Rate != Was)
	{
		if (Was == 1.0f)
			S.Gravity = pEnt->pev->gravity;
		pEnt->pev->velocity = pEnt->pev->velocity * (Rate / Was);
		pEnt->pev->gravity = Rate == 1.0f ? S.Gravity : (S.Gravity ? S.Gravity : 1.0f) * Rate * Rate; // (the engine reads 0 as 1)
		S.Rate = Rate == 1.0f ? 0 : Rate;
		if (IScripted *pScripted = pEnt->GetScripted())
			pScripted->Script_StretchTimers(Was / Rate); // its waiting events, at the new pace
	}
	return Rate;
}
