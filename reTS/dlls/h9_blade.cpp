/***
 *
 *	HAVOC 9: the directional fight of the katana and the knives, the server's half (h9_blade 1). The rule is common/h9_blade.h; the cut, the guard and the
 *	throw themselves are CTSGun::BladeFrame's (ts_gun.cpp), which the client predicts. Here: the cvars, who stops whose cut, the
 *	stamina, the disarm, what the others see, and the bots.
 *
 *	A player's state lives in his gun, in the four slots of weapon_data that go to his own game (CTSGun::Blade).
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "gamerules.h"
#include "usercmd.h"
#include "game.h"
#include "ts_gun.h"
#include "h9_blade_srv.h"
#include "h9_instance.h"
#include "h9_meleelag.h"
#include "../common/h9_meleelag.h"
#include "h9_ctxanim_kinds.h"
#include "ts_worldgun.h"

bool TSWeaponBound(CBasePlayer* pPlayer, int type); // ts_gun.cpp

using namespace h9blade;

static cvar_t h9_blade = {"h9_blade", "1", FCVAR_SERVER}; // 1: the katana cuts and guards in directions, in every mode. 0: TS's own katana
static cvar_t h9_blade_strike = {"h9_blade_strike", "0.15"};          // seconds from letting go to the hit: the window of a clash too
static cvar_t h9_blade_quick = {"h9_blade_quick", "0.2"};             // held no longer than this it is a quick cut
static cvar_t h9_blade_full = {"h9_blade_full", "0.6"};               // held this long it is as hard as it gets
static cvar_t h9_blade_tire = {"h9_blade_tire", "1.5"};               // held longer than this it gets weaker again, down to a quick cut a second later, and costs h9_blade_cost_tire; 0 never
static cvar_t h9_blade_quick_damage = {"h9_blade_quick_damage", "0.15"}; // times the katana's damage of a quick cut; it grows from there with the time held
static cvar_t h9_blade_charge = {"h9_blade_charge", "1.6"};           // times the katana's damage at full charge
static cvar_t h9_blade_arc = {"h9_blade_arc", "120"};                 // degrees a guard covers
static cvar_t h9_blade_arc_duel = {"h9_blade_arc_duel", "180"};       // the same in the Duel mode: all that is in front of him, and nothing behind
static cvar_t h9_blade_perfect = {"h9_blade_perfect", "0.25"};        // a guard not older than this blocks for h9_blade_cost_perfect
static cvar_t h9_blade_mirror = {"h9_blade_mirror", "0"};             // 1: in the Duel mode a guard on the opposite side blocks as well, just in time too: up for down, left for right
static cvar_t h9_blade_cost_quick = {"h9_blade_cost_quick", "8"};     // stamina (of 100): a quick cut
static cvar_t h9_blade_cost_charged = {"h9_blade_cost_charged", "15"};
static cvar_t h9_blade_cost_guard = {"h9_blade_cost_guard", "3"};     // raising the guard
static cvar_t h9_blade_cost_hold = {"h9_blade_cost_hold", "5"};      // holding it, a second
static cvar_t h9_blade_cost_tire = {"h9_blade_cost_tire", "15"};     // a raised cut held too long, a second
static cvar_t h9_blade_cost_feint = {"h9_blade_cost_feint", "20"};   // a raised cut turned into a guard: dearer than a cut, so that doing it over and over empties him
static cvar_t h9_blade_cost_block = {"h9_blade_cost_block", "4"};    // blocking a quick cut or a knife
static cvar_t h9_blade_cost_block_charged = {"h9_blade_cost_block_charged", "7"};
static cvar_t h9_blade_cost_perfect = {"h9_blade_cost_perfect", "-25"}; // below 0 it gives stamina back
static cvar_t h9_blade_kill = {"h9_blade_kill", "100"};              // stamina that a kill gives back in the Duel mode, 0 none
static cvar_t h9_blade_cost_auto = {"h9_blade_cost_auto", "1.5"};     // times the price of a block whose side the player's own game picked (cl_h9_blade_block 3)
static cvar_t h9_blade_cost_blocked = {"h9_blade_cost_blocked", "33"}; // a cut that was blocked, instead of the cut's own price
static cvar_t h9_blade_cost_clash = {"h9_blade_cost_clash", "0"};    // each, instead of the cut's own price
static cvar_t h9_blade_rest = {"h9_blade_rest", "0.6"};               // seconds after a cut before the stamina refills
static cvar_t h9_blade_walk = {"h9_blade_walk", "1"};                // whoever walks gets his stamina back faster, whoever runs none: 1 in the Duel mode, 2 in every mode, 0 never
static cvar_t h9_blade_refill_walk = {"h9_blade_refill_walk", "2"};  // times the usual 15 a second while he walks or stands
static cvar_t h9_blade_refill_run = {"h9_blade_refill_run", "0"};    // and while he runs
static cvar_t h9_blade_kick_wait = {"h9_blade_kick_wait", "3"};      // seconds from one jump kick with a blade in the hands to the next; 0: TS's own 0.7
static cvar_t h9_blade_bot_parry = {"h9_blade_bot_parry", "65"};      // percent of the raised blades a bot guards against on the right side
static cvar_t h9_blade_bot_throw = {"h9_blade_bot_throw", "4"};        // percent a second that a bot throws its blade at an enemy 160 to 500 units off
static cvar_t h9_blade_bot_catch = {"h9_blade_bot_catch", "50"};      // percent of the blades thrown at a bot that it strikes down
static cvar_t h9_blade_bot_windup = {"h9_blade_bot_windup", "0.3"};   // seconds a bot's blade is up at the least before it cuts: long enough to see its side
static cvar_t h9_blade_bot_quick = {"h9_blade_bot_quick", "30"};      // percent of a bot's cuts that are quick ones, let go as soon as they are up
static cvar_t h9_blade_bot_feint = {"h9_blade_bot_feint", "20"};      // and those it only shows: its guard goes up in their place, and it cuts from another side
static cvar_t h9_blade_bot_perfect = {"h9_blade_bot_perfect", "30"};  // percent of its guards that it holds back until the cut comes down: just in time
static cvar_t h9_duel_indicators = {"h9_duel_indicators", "1"};       // 0: no player's game shows the directions of cuts and guards, his own or an enemy's
static cvar_t h9_blade_log = {"h9_blade_log", "0"};                   // 1: every cut, block, clash and disarm in the console

static cvar_t* const s_cvars[] = {&h9_blade, &h9_blade_mirror, &h9_blade_kill, &h9_blade_tire, &h9_blade_cost_tire, &h9_blade_walk, &h9_blade_refill_walk, &h9_blade_refill_run, &h9_blade_kick_wait, &h9_blade_bot_throw, &h9_blade_bot_catch, &h9_blade_strike, &h9_blade_quick, &h9_blade_full, &h9_blade_quick_damage, &h9_duel_indicators, &h9_blade_charge, &h9_blade_arc, &h9_blade_arc_duel, &h9_blade_perfect,
	&h9_blade_cost_quick, &h9_blade_cost_charged, &h9_blade_cost_guard, &h9_blade_cost_hold, &h9_blade_cost_feint, &h9_blade_cost_block,
	&h9_blade_cost_block_charged, &h9_blade_cost_perfect, &h9_blade_cost_auto, &h9_blade_cost_blocked, &h9_blade_cost_clash, &h9_blade_rest, &h9_blade_bot_parry, &h9_blade_bot_windup, &h9_blade_bot_quick, &h9_blade_bot_feint, &h9_blade_bot_perfect, &h9_blade_log};

static const int MAX_SLOT = 128;
static const float SPENT_UNTIL = 20.0f; // stamina at which he has his grip back
static const float SEND_EVERY = 0.15f;  // seconds between two messages of the bar while a guard is held
static const float BOT_SEES = 110.0f;   // units: how near a raised blade is to be a bot's business

struct Slot
{
	int wish;
	bool spent;
	bool rested;   // the bar was told after the last pause
	float rest;    // seconds until it refills
	float killed;  // game time of a kill that gave him his stamina back: the cut that did it costs nothing more
	float send;
	float kick;    // game time from which he may jump kick again
	float heavy;   // times the stamina all of it costs him, by the weapon he holds as the katana (Adventure); 0 is 1
	int ran;       // how he moved when the bar was last told: 1 he ran, 2 he backed up
	char told[40]; // the physinfo key's value
	// a bot
	float hold;    // how long it holds this cut
	int threat;    // whose raised blade it answers, and how
	int answer;    // the guard's direction, DIR_NONE for no answer
	float answerIn;
	bool waits;    // not before the cut comes down: the guard is a perfect one then
	int foe;       // the swordsman it walks up to, 0 none
	float foeAt;   // how far off he is
	int mood;      // its feet: MOOD_*
	float moodFor; // seconds left of it
	float side;    // which way round him, -1 or 1
	Vector eyes;   // where it looks: RCBot turns v_angle its own way every frame
	Vector to;     // where it strolls while its katana rests
	float walk;    // seconds left of that walk; below 0 it stands, until 0
	bool strolls;
	float tossIn;  // seconds until it thinks of throwing again
	float toss;    // seconds left of a throw it has begun
	int plan;      // its next cut: PLAN_*
	bool shows;    // the one that is up now is a feint
	bool feinted;  // the last one was only shown,
	int shown;     // from this side
	float feint;   // seconds its guard stays up after it
	int flying;    // the thrown blade it has made up its mind about
	bool catches;
};

enum { PLAN_NONE, PLAN_FULL, PLAN_QUICK, PLAN_FEINT }; // a bot's cut: held, let go at once, or only shown

// A bot's feet in a sword fight
enum
{
	MOOD_PRESS, // up to him, to cut
	MOOD_CIRCLE, // round him, just out of reach
	MOOD_BACK, // a step or two away
	MOOD_HOLD, // it stands and breathes, facing him
};
static const float FEET_SEE = 900.0f;  // units: from here on they face and close in
static const float FEET_NEAR = 220.0f; // within this it does not jump, duck or dive any more
static const float FEET_CUT = 74.0f;   // a cut let go here still lands (the reach is 50 from the eyes to his skin)

static Slot s_slot[MAX_SLOT + 1];

static Slot& Of(CBasePlayer* p)
{
	const int i = p->entindex();
	return s_slot[i >= 1 && i <= MAX_SLOT ? i : 0];
}

static void Log(const char* text)
{
	if (h9_blade_log.value != 0.0f)
		g_engfuncs.pfnServerPrint(text);
}

static const char* Name(int dir)
{
	static const char* const names[DIR_COUNT] = {"none", "left", "right", "overhead", "thrust"};
	return names[IsDir(dir) ? dir : 0];
}

void H9Blade_LogCut(CBasePlayer* pPlayer, const State& s, int met, float dmg)
{
	static const char* const what[3] = {"misses", "hits", "is held off"};
	Log(UTIL_VarArgs("blade: %s cuts from the %s, charge %d, %.0f: %s\n", STRING(pPlayer->pev->netname), Name(s.dir), s.charge, dmg, what[met]));
}

bool H9Blade_Here()
{
	return h9_blade.value >= 1.0f;
}

// The gun of a living player with the katana or a knife in his hands, while the directions are on
static CTSGun* Gun(CBasePlayer* p)
{
	if (p == nullptr || !H9Blade_Here() || !p->IsAlive())
		return nullptr;
	CTSGun* g = GetPlayerTSGun(p);
	return g != nullptr && Fights(g->m_weaponType) && p->m_pActiveItem == g ? g : nullptr;
}

static CTSGun* Katana(CBasePlayer* p)
{
	CTSGun* g = Gun(p);
	return g != nullptr && g->m_weaponType == TSW_KATANA ? g : nullptr;
}

static bool OnGuard(CBasePlayer* p, CTSGun* g)
{
	return g != nullptr && g->Blade().phase == PHASE_GUARD && p->m_flMeleeBar > 0.1f;
}

static void Lower(CTSGun* g, bool refuse)
{
	State s = g->Blade();
	Go(s, PHASE_IDLE);
	if (refuse)
		s.refused = s.dir;
	g->SetBlade(s);
}

void H9Blade_Init()
{
	for (cvar_t* c : s_cvars)
		CVAR_REGISTER(c);
}

void H9Blade_Leave(int slot)
{
	if (slot < 1 || slot > MAX_SLOT)
		return;
	s_slot[slot] = Slot();
	s_slot[slot].told[0] = '?'; // whatever the slot's physinfo holds, he is told again
}

void H9Blade_Spawned(CBasePlayer* pPlayer)
{
	Slot& t = Of(pPlayer);
	t.spent = false;
	t.rest = t.kick = t.killed = 0.0f;
	t.threat = 0;
	if (CTSGun* g = GetPlayerTSGun(pPlayer))
		g->SetBlade(Fresh());
}

bool H9Blade_MayKick(CBasePlayer* pPlayer)
{
	return Gun(pPlayer) == nullptr || gpGlobals->time >= Of(pPlayer).kick;
}

void H9Blade_Kicked(CBasePlayer* pPlayer)
{
	if (Gun(pPlayer) != nullptr)
		Of(pPlayer).kick = gpGlobals->time + V_max(h9_blade_kick_wait.value, 0.0f);
}

void H9Blade_MapStart()
{
	for (int i = 1; i <= MAX_SLOT; i++)
		H9Blade_Leave(i);
}

// The Specialists' own sounds, all precached with the weapons (TS_util.cpp): blade on blade is the katana's hit1, two that
// clash at its own pitch, a blow parried higher, one parried just in time higher still, the katana knocked away lower
static const char* const kBlades = "weapons/katana/hit1.wav";

// Blade on blade: a shower off the edge, away from the one who struck, and its light on both of them. `hard`: a clash, a charged cut
// stopped, a guard raised just in time.
static void Clang(CBaseEntity* a, CBaseEntity* b, const char* sample, int pitch, int dir, bool hard)
{
	const Vector at = (a->pev->origin + b->pev->origin) * 0.5f + Vector(0, 0, dir == DIR_OVER ? 32 : (dir == DIR_THRUST ? 12 : 20));
	const Vector away = (b->pev->origin - a->pev->origin).Normalize() * 0.35f + Vector(0, 0, 0.6f);
	UTIL_Sparks(at);
	if (hard)
		UTIL_Sparks(at);
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
	WRITE_BYTE(TE_STREAK_SPLASH);
	WRITE_COORD(at.x);
	WRITE_COORD(at.y);
	WRITE_COORD(at.z);
	WRITE_COORD(away.x);
	WRITE_COORD(away.y);
	WRITE_COORD(away.z);
	WRITE_BYTE(5); // the orange of the engine's own sparks
	WRITE_SHORT(hard ? 46 : 22);
	WRITE_SHORT(hard ? 150 : 110);
	WRITE_SHORT(hard ? 190 : 130);
	MESSAGE_END();
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, at);
	WRITE_BYTE(TE_DLIGHT);
	WRITE_COORD(at.x);
	WRITE_COORD(at.y);
	WRITE_COORD(at.z);
	WRITE_BYTE(hard ? 16 : 10); // tens of units
	WRITE_BYTE(255);
	WRITE_BYTE(190);
	WRITE_BYTE(110);
	WRITE_BYTE(hard ? 2 : 1); // tenths of a second
	WRITE_BYTE(60);
	MESSAGE_END();
	EMIT_SOUND_DYN(ENT(a->pev), CHAN_BODY, sample, VOL_NORM, 0.8f, 0, pitch + RANDOM_LONG(-3, 3));
}

static bool BareHands(CBasePlayer* p)
{
	CTSGun* g = GetPlayerTSGun(p);
	return g != nullptr && g->m_weaponType == TSW_MELEE;
}

// In the group room of the Duel mode a bot nobody fights walks about: a stretch in some direction where the floor goes on, a stop, another.
static void Stroll(CBasePlayer* p, usercmd_s* cmd)
{
	Slot& t = Of(p);
	const float dt = cmd->msec * 0.001f;
	if (!t.strolls)
	{
		t.strolls = true;
		t.eyes = p->pev->v_angle;
		t.walk = -RANDOM_FLOAT(0.2f, 2.0f);
		t.to = p->pev->origin;
	}
	const Vector way = t.to - p->pev->origin;
	if (t.walk > 0.0f)
	{
		t.walk -= dt;
		TraceResult tr;
		UTIL_TraceLine(p->pev->origin, p->pev->origin + Vector(way.x, way.y, 0).Normalize() * 44.0f, dont_ignore_monsters, p->edict(), &tr);
		if (t.walk <= 0.0f || way.Length2D() < 24.0f || tr.flFraction < 1.0f)
			t.walk = -RANDOM_FLOAT(0.8f, 4.0f);
	}
	else if ((t.walk += dt) >= 0.0f)
	{
		t.walk = -0.3f;
		const float yaw = RANDOM_FLOAT(0.0f, 6.2831f), far = RANDOM_FLOAT(120.0f, 420.0f);
		const Vector ahead(cosf(yaw), sinf(yaw), 0);
		TraceResult tr;
		UTIL_TraceHull(p->pev->origin, p->pev->origin + ahead * far, ignore_monsters, human_hull, p->edict(), &tr);
		const float clear = tr.flFraction * far - 24.0f;
		bool floor = clear > 70.0f;
		for (float d = 40.0f; floor && d <= clear; d += 40.0f)
		{
			const Vector at = p->pev->origin + ahead * d;
			UTIL_TraceLine(at, at - Vector(0, 0, 60), ignore_monsters, p->edict(), &tr);
			floor = tr.flFraction < 1.0f && UTIL_PointContents(tr.vecEndPos + Vector(0, 0, 2)) != CONTENTS_WATER;
		}
		if (floor)
		{
			t.to = p->pev->origin + ahead * clear;
			t.walk = clear / 80.0f + 1.0f;
		}
	}
	const float want = t.walk > 0.0f ? UTIL_VecToYaw(way) : t.eyes.y, turn = 160.0f * dt;
	const float off = UTIL_AngleDiff(want, t.eyes.y);
	t.eyes.y = UTIL_AngleMod(t.eyes.y + V_min(V_max(off, -turn), turn));
	t.eyes.x = t.eyes.z = 0.0f;
	cmd->viewangles = t.eyes;
	cmd->forwardmove = t.walk > 0.0f && fabs(off) < 50.0f ? 110.0f : 0.0f;
	cmd->sidemove = cmd->upmove = 0.0f;
	cmd->buttons = cmd->forwardmove > 0.0f ? IN_FORWARD : 0;
}

// RCBot walks up to an enemy with a hand weapon in Natural Selection only: here two of them with katanas circled each other for good.
// So a bot in a sword fight (a katana against a katana, or one of the two knocked out of his hands) has its feet, its eyes and the
// start of its cuts from here. The command is the engine's own copy (pfnRunPlayerMove) and is read after CmdStart.
static void BotFeet(CBasePlayer* p, usercmd_s* cmd)
{
	Slot& t = Of(p);
	const int last = t.foe;
	t.foe = 0;
	if ((p->pev->flags & (FL_FAKECLIENT | FL_FROZEN)) != FL_FAKECLIENT || !H9Blade_Here() || !p->IsAlive() || p->pev->iuser1 != 0)
		return;
	const char* only = g_engfuncs.pfnGetPhysicsKeyValue(p->edict(), H9BLADE_FOE_KEY);
	const int one = only != nullptr ? atoi(only) : 0;
	if (one != 0)
		cmd->buttons &= ~IN_ATTACK2; // RCBot throws a knife with it, and it has only this one
	CTSGun* mine = one != 0 ? Gun(p) : Katana(p); // a knife fight is RCBot's own, but for a duel's
	if (mine == nullptr && !BareHands(p))
		return;
	const bool knife = mine != nullptr && Small(mine->m_weaponType);
	const char* rests = g_engfuncs.pfnGetPhysicsKeyValue(p->edict(), H9BLADE_REST_KEY);
	if (rests != nullptr && rests[0] == '1')
	{
		p->pev->fixangle = 0;
		Stroll(p, cmd);
		return;
	}
	t.strolls = false;

	CBasePlayer* foe = nullptr;
	float best = FEET_SEE;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer* o = one == 0 || one == i ? (CBasePlayer*)UTIL_PlayerByIndex(i) : nullptr;
		if (o == nullptr || o == p || !o->IsAlive() || o->pev->iuser1 != 0 || (o->pev->effects & EF_NODRAW) != 0 || o->pev->solid == SOLID_NOT || H9Instance_Apart(o->pev, p->pev))
			continue;
		if (one == 0 && Katana(o) == nullptr && (mine == nullptr || !BareHands(o)))
			continue;
		float d = (o->pev->origin - p->pev->origin).Length();
		if (i == last)
			d *= 0.7f; // it stays with the one it fights
		if (d < best && fabs(o->pev->origin.z - p->pev->origin.z) < 60.0f && g_pGameRules->PlayerRelationship(p, o) != GR_TEAMMATE && p->FVisible(o))
		{
			best = d;
			foe = o;
		}
	}
	if (foe == nullptr)
	{
		if (one != 0) // out of his sight: no blow at whoever RCBot's own mind is on
			cmd->buttons &= ~IN_ATTACK;
		return;
	}
	t.foe = foe->entindex();
	const float dt = cmd->msec * 0.001f;
	const Vector to = foe->pev->origin - p->pev->origin;
	const float dist = to.Length2D();
	t.foeAt = dist;

	// its eyes: on his chest, no faster than a hand turns
	Vector aim = foe->pev->origin + Vector(0, 0, 8);
	if (t.toss > 0.0f && mine != nullptr) // where he will be, and as much above as the blade falls on its way (ts_grenades.cpp, Gravity)
	{
		const float flight = dist / (knife ? 1900.0f : 1000.0f);
		aim = aim + foe->pev->velocity * (flight * 0.7f);
		aim.z += 0.5f * CVAR_GET_FLOAT("sv_gravity") * (knife ? 0.75f : 0.85f) * flight * flight;
	}
	const Vector want = UTIL_VecToAngles(aim - p->EyePosition());
	const float turn = 420.0f * dt;
	Vector look = last != 0 ? t.eyes : p->pev->v_angle;
	look.y += V_min(V_max(UTIL_AngleDiff(want.y, look.y), -turn), turn);
	look.x += V_min(V_max(UTIL_AngleDiff(-want.x, look.x), -turn), turn);
	look.y = UTIL_AngleMod(look.y);
	look.z = 0.0f;
	t.eyes = look;
	cmd->viewangles = look;
	// A respawn or a teleport sets fixangle, and the engine clears it only as it tells a real client: a bot kept it for good, the engine
	// took no view from its command, and it cut wherever RCBot's own mind looked
	p->pev->fixangle = 0;
	const bool faces = fabs(UTIL_AngleDiff(want.y, look.y)) < 35.0f;

	// its mind
	const int phase = mine != nullptr ? mine->Blade().phase : (int)PHASE_IDLE;
	const bool tired = p->m_flMeleeBar < 30.0f;
	t.moodFor -= dt;
	if (t.moodFor <= 0.0f || last != t.foe || (tired && t.mood == MOOD_PRESS && phase == PHASE_IDLE))
	{
		const int dice = RANDOM_LONG(0, 99);
		// Never twice away or round him in a row: a tired one fled until it had its breath back, the other ran after it, and the two went in circles
		const bool stood = last == t.foe && (t.mood == MOOD_BACK || t.mood == MOOD_CIRCLE);
		if (tired)
			t.mood = !stood && dice < 40 ? MOOD_BACK : MOOD_HOLD;
		else
			t.mood = stood || dice < 84 ? MOOD_PRESS : (dice < 91 ? MOOD_CIRCLE : MOOD_BACK);
		t.moodFor = t.mood == MOOD_PRESS ? RANDOM_FLOAT(0.9f, 2.0f) : (t.mood == MOOD_HOLD ? RANDOM_FLOAT(0.5f, 0.9f) : RANDOM_FLOAT(0.3f, 0.6f));
		t.side = RANDOM_LONG(0, 1) != 0 ? 1.0f : -1.0f;
	}

	// its feet
	const float pace = p->pev->maxspeed > 1.0f ? p->pev->maxspeed : 270.0f;
	const float keep = t.mood == MOOD_PRESS ? (knife ? 44.0f : 52.0f) : (t.mood == MOOD_CIRCLE ? 100.0f : 150.0f);
	float ahead = dist > keep + 12.0f ? 1.0f : (dist < keep - 12.0f ? -0.7f : 0.0f);
	float side = dist < 170.0f && t.mood == MOOD_CIRCLE ? t.side * 0.35f : 0.0f;
	if (t.mood == MOOD_HOLD && dist < 260.0f)
		ahead = 0.0f;
	if (t.toss > 0.0f)
		ahead = side = 0.0f;
	UTIL_MakeVectors(Vector(0, look.y, 0));
	TraceResult tr;
	if (ahead < 0.0f)
	{
		UTIL_TraceLine(p->pev->origin, p->pev->origin - gpGlobals->v_forward * 48.0f, dont_ignore_monsters, p->edict(), &tr);
		if (tr.flFraction < 1.0f) // its back to the wall: it stands
			ahead = 0.0f;
	}
	if (side != 0.0f)
	{
		UTIL_TraceLine(p->pev->origin, p->pev->origin + gpGlobals->v_right * (t.side * 48.0f), dont_ignore_monsters, p->edict(), &tr);
		if (tr.flFraction < 1.0f)
			t.side = -t.side;
	}
	// Where only a walk gives the stamina back it walks to get its breath: a tired one always, one that has less than it wants while the other is
	// not at its blade's reach. It runs to cut
	Numbers n;
	if (mine != nullptr && phase == PHASE_IDLE && p->m_flMeleeBar < (dist > 200.0f ? 85.0f : 60.0f) && (tired || t.mood != MOOD_PRESS || dist > 200.0f) && H9Blade_Numbers(p, n) && n.run < n.walk)
	{
		ahead = V_min(V_max(ahead, -0.5f), 0.5f);
		side = V_min(V_max(side, -0.3f), 0.3f);
	}
	cmd->forwardmove = ahead * pace;
	cmd->sidemove = side * pace;
	if (dist < FEET_NEAR || one != 0) // and in a duel never: a dive takes it out of the square
		cmd->buttons &= ~(IN_JUMP | IN_DUCK | IN_ALT1);

	// its hands: a cut begins as he comes within a step; H9Blade_Bot ends it
	cmd->buttons &= ~(IN_ATTACK | IN_ATTACK2 | IN_RELOAD);
	if (mine == nullptr)
	{
		if (faces && dist < 64.0f && RANDOM_LONG(0, 5) == 0)
			cmd->buttons |= RANDOM_LONG(0, 2) != 0 ? IN_ATTACK : IN_ATTACK2;
	}
	else if (faces && t.mood == MOOD_PRESS && dist < (knife || t.plan == PLAN_QUICK ? FEET_CUT : FEET_CUT + 45.0f) && !tired) // (a quick one has no time to walk up)
		cmd->buttons |= IN_ATTACK;
}

void H9Blade_CmdStart(CBasePlayer* pPlayer, const usercmd_s* cmd)
{
	Of(pPlayer).wish = cmd->impact_index;
	if ((pPlayer->pev->flags & FL_FAKECLIENT) != 0)
		BotFeet(pPlayer, const_cast<usercmd_s*>(cmd));
}

int H9Blade_Wish(CBasePlayer* pPlayer)
{
	return Of(pPlayer).wish;
}

float H9Blade_ChargeLeast()
{
	return V_max(h9_blade_quick_damage.value, 0.0f);
}

float H9Blade_ChargeMost()
{
	return h9_blade_charge.value;
}

// He plays the Duel mode: the key is that mode's
static bool Duels(CBasePlayer* pPlayer)
{
	const char* rests = g_engfuncs.pfnGetPhysicsKeyValue(pPlayer->edict(), H9BLADE_REST_KEY);
	return rests != nullptr && rests[0] != 0;
}

bool H9Blade_InDuelMode(CBasePlayer* pPlayer)
{
	return Duels(pPlayer);
}

bool H9Blade_Rests(CBasePlayer* pPlayer)
{
	const char* rests = g_engfuncs.pfnGetPhysicsKeyValue(pPlayer->edict(), H9BLADE_REST_KEY);
	return rests != nullptr && rests[0] == '1';
}

// A cut that landed a while ago and is looked at now (h9_meleelag.cpp): what it was, and how long before it the one it is meant for was in his picture
static const State* s_late;
static float s_lead;

void H9Blade_Late(const State* cut, float lead)
{
	s_late = cut;
	s_lead = cut != nullptr ? lead : 0.0f;
}

static State CutOf(CTSGun* g) { return s_late != nullptr ? *s_late : g->Blade(); }

// By his own picture: with a ping his guard is younger here than it was there as the blow came
static bool JustInTime(CBasePlayer* p, CTSGun* g)
{
	return h9meleelag::GuardAge(g->Blade().t, s_late != nullptr ? s_lead : H9MeleeLag_Lead(p)) <= h9_blade_perfect.value;
}

// Whether his guard also stops what comes from the opposite side
static bool Either(CBasePlayer* pPlayer)
{
	return h9_blade_mirror.value > 0.0f && Duels(pPlayer);
}

bool H9Blade_Numbers(CBasePlayer* pPlayer, Numbers& n)
{
	if (!H9Blade_Here())
		return false;
	const char* rests = g_engfuncs.pfnGetPhysicsKeyValue(pPlayer->edict(), H9BLADE_REST_KEY);
	n.rests = rests != nullptr && rests[0] == '1';
	n.strike = V_min(V_max(h9_blade_strike.value, 0.0f), 1.0f);
	n.quick = V_min(V_max(h9_blade_quick.value, 0.0f), 2.0f);
	n.full = V_min(V_max(h9_blade_full.value, 0.0f), 5.0f);
	n.tires = h9_blade_tire.value > 0.0f ? V_min(V_max(h9_blade_tire.value, V_max(n.quick, n.full)), 10.0f) : 0.0f; // never before it is full
	n.marks = h9_duel_indicators.value != 0.0f;
	if (h9_blade_walk.value >= 2.0f || (h9_blade_walk.value >= 1.0f && rests != nullptr && rests[0] != 0)) // the key is the Duel mode's
	{
		n.walk = V_min(V_max(h9_blade_refill_walk.value, 0.0f), 10.0f);
		n.run = V_min(V_max(h9_blade_refill_run.value, 0.0f), 10.0f);
	}
	n.either = Either(pPlayer);
	const CTSGun* g = GetPlayerTSGun(pPlayer);
	n.bound = Of(pPlayer).heavy > 0.0f || TSWeaponBound(pPlayer, g != nullptr && Fights(g->m_weaponType) ? g->m_weaponType : TSW_KATANA); // an Adventure item's stand-in would be handed straight back
	return true;
}

// ---- stamina -------------------------------------------------------------------------------------------------------------------

static float Heavy(CBasePlayer* p)
{
	const float heavy = Of(p).heavy;
	return heavy > 0.0f ? heavy : 1.0f;
}

static void Drain(CBasePlayer* p, float amount)
{
	if (amount > 0.0f)
		p->UpdateMeleeBar(amount * Heavy(p));
}

void H9Blade_Emptied(CBasePlayer* pPlayer)
{
	CTSGun* g = Gun(pPlayer);
	if (g == nullptr)
		return;
	Lower(g, false);
	Of(pPlayer).spent = true;
}

bool H9Blade_Spent(CBasePlayer* pPlayer)
{
	return Of(pPlayer).spent && Gun(pPlayer) != nullptr;
}

static void Disarm(CBasePlayer* p)
{
	if (p->m_flSpawnProtectTime >= gpGlobals->time || !p->DropWeapon(-2, 1000.0f))
		return;
	Of(p).spent = false;
	EMIT_SOUND_DYN(ENT(p->pev), CHAN_ITEM, kBlades, VOL_NORM, 0.8f, 0, 85); // lower: the katana flies out of his hands
	Log(UTIL_VarArgs("blade: %s is disarmed\n", STRING(p->pev->netname)));
}

void H9Blade_Struck(CBasePlayer* pPlayer)
{
	if (pPlayer->IsAlive() && H9Blade_Spent(pPlayer))
		Disarm(pPlayer);
}

// He killed somebody in the Duel mode: his stamina is back, and his grip, before the next one comes
void H9Blade_Killed(CBasePlayer* pKiller)
{
	if (!H9Blade_Here() || h9_blade_kill.value <= 0.0f || !pKiller->IsAlive() || !Duels(pKiller))
		return;
	Slot& t = Of(pKiller);
	if (pKiller->m_flMeleeBar < 0.01f)
		pKiller->m_flNextAttack = 0.0f; // the pause of an empty bar
	pKiller->m_flMeleeBar = V_min(V_max(pKiller->m_flMeleeBar, 0.0f) + h9_blade_kill.value, 100.0f);
	pKiller->UpdateMeleeBar(0.0f);
	if (pKiller->m_flMeleeBar >= SPENT_UNTIL)
		t.spent = false;
	t.killed = gpGlobals->time;
}

float H9Blade_Price(CBasePlayer* pPlayer, bool charged)
{
	return V_max(0.0f, charged ? h9_blade_cost_charged.value : h9_blade_cost_quick.value) * Heavy(pPlayer);
}

void H9Blade_Pay(CBasePlayer* pPlayer, int ev, bool charged)
{
	if (ev == EVENT_LAND && Of(pPlayer).killed > 0.0f && Of(pPlayer).killed == gpGlobals->time)
		return;
	switch (ev)
	{
	case EVENT_GUARD: Drain(pPlayer, h9_blade_cost_guard.value); break;
	case EVENT_FEINT: Drain(pPlayer, h9_blade_cost_feint.value); break;
	case EVENT_LAND: Drain(pPlayer, charged ? h9_blade_cost_charged.value : h9_blade_cost_quick.value); break;
	default: break;
	}
}

// his speed the way he looks, along the floor
static float Ahead(CBasePlayer* p)
{
	const float yaw = p->pev->v_angle.y * (float)(M_PI / 180.0);
	return p->pev->velocity.x * cosf(yaw) + p->pev->velocity.y * sinf(yaw);
}

bool H9Blade_Stamina(CBasePlayer* p, float dt)
{
	Slot& t = Of(p);
	// what his own game may know of it (common/h9_blade.h ReadKey)
	{
		char key[40] = "";
		Numbers n;
		if (H9Blade_Numbers(p, n))
			WriteKey(key, sizeof(key), n);
		if (0 != strcmp(key, t.told))
		{
			strcpy(t.told, key);
			g_engfuncs.pfnSetPhysicsKeyValue(p->edict(), H9BLADE_KEY, key);
		}
	}
	if (p->m_flMeleeBar >= SPENT_UNTIL)
		t.spent = false;
	CTSGun* g = Gun(p);
	if (g == nullptr)
	{
		t.rest = 0.0f;
		return false;
	}
	const State s = g->Blade();
	if (s.phase == PHASE_GUARD)
	{
		t.send -= dt;
		p->m_flMeleeBar -= V_max(h9_blade_cost_hold.value, 0.0f) * Heavy(p) * dt;
		if (p->m_flMeleeBar < 0.01f || t.send <= 0.0f)
		{
			t.send = SEND_EVERY;
			p->UpdateMeleeBar(0.0f); // tells him; empty: the lockout, and H9Blade_Emptied
		}
		t.rested = false;
		return true;
	}
	if (s.phase == PHASE_CHARGE || s.phase == PHASE_STRIKE)
	{
		t.rest = h9_blade_rest.value;
		t.rested = false;
		Numbers n;
		if (s.phase == PHASE_CHARGE && p->m_flMeleeBar >= 0.01f && H9Blade_Numbers(p, n) && Tires(s, n))
		{
			t.send -= dt;
			p->m_flMeleeBar -= V_max(h9_blade_cost_tire.value, 0.0f) * Heavy(p) * dt;
			if (p->m_flMeleeBar < 0.01f || t.send <= 0.0f)
			{
				t.send = SEND_EVERY;
				p->UpdateMeleeBar(0.0f); // empty: the lockout, and the blade falls
			}
		}
		return true;
	}
	if (t.rest > 0.0f)
	{
		t.rest -= dt;
		return true;
	}
	if (!t.rested && p->m_flMeleeBar >= 0.01f) // an empty bar told again would lock him out again
	{
		t.rested = true;
		p->UpdateMeleeBar(0.0f); // from here his game refills it as this one does
	}
	// from a walk to a run or back: his game reckons with his own speed, and is told where the bar stands
	const float speed = p->pev->velocity.Length2D();
	const int runs = (Running(speed, p->pev->maxspeed) ? 1 : 0) | (Backing(Ahead(p), speed) ? 2 : 0);
	t.send -= dt;
	if (runs != t.ran && t.send <= 0.0f && p->m_flMeleeBar >= 0.01f && p->m_flMeleeBar < 100.0f)
	{
		t.ran = runs;
		t.send = SEND_EVERY;
		p->UpdateMeleeBar(0.0f);
	}
	return false;
}

float H9Blade_Refill(CBasePlayer* p)
{
	Numbers n;
	return Gun(p) != nullptr && H9Blade_Numbers(p, n) ? Refill(n, p->pev->velocity.Length2D(), p->pev->maxspeed, Ahead(p)) : 1.0f;
}

// ---- a blow and who stops it ---------------------------------------------------------------------------------------------------

static bool Faces(CBaseEntity* p, CBaseEntity* other)
{
	const Vector d = other->pev->origin - p->pev->origin;
	return InFront(p->pev->v_angle.y, d.x, d.y, h9_blade_arc.value);
}

// Whether his guard reaches round to there: as far as he faces, further in the Duel mode
static bool Covers(CBasePlayer* p, CBaseEntity* other)
{
	const Vector d = other->pev->origin - p->pev->origin;
	return InFront(p->pev->v_angle.y, d.x, d.y, Duels(p) ? h9_blade_arc_duel.value : h9_blade_arc.value);
}

static const float kHardBlow = 30.0f; // a creature's blow of this much is as a charged cut

// What a blow his guard took costs him
static void Took(CBasePlayer* p, bool perfect, bool hard, bool helped, float part = 1.0f)
{
	if (perfect && h9_blade_cost_perfect.value < 0.0f) // just in time: it gives him some back
	{
		p->m_flMeleeBar = V_min(p->m_flMeleeBar - h9_blade_cost_perfect.value, 100.0f);
		p->UpdateMeleeBar(0.0f);
		return;
	}
	p->UpdateMeleeBar(part * Heavy(p) * (perfect ? h9_blade_cost_perfect.value :
		(hard ? h9_blade_cost_block_charged.value : h9_blade_cost_block.value) * (helped ? V_max(h9_blade_cost_auto.value, 0.0f) : 1.0f)));
	if (p->m_flMeleeBar < 0.01f)
		Disarm(p); // the blow was the last his arms could take
}

static void Blocked(CBasePlayer* pAttacker, CTSGun* a, CBasePlayer* pVictim, CTSGun* v, bool charged)
{
	const bool helped = (Of(pVictim).wish & WISH_AUTO) != 0;
	const bool perfect = !helped && JustInTime(pVictim, v);
	Clang(pAttacker, pVictim, kBlades, perfect ? 130 : 112, v->Blade().dir, perfect || charged);
	Log(UTIL_VarArgs("blade: %s blocks %s from the %s%s\n", STRING(pVictim->pev->netname), STRING(pAttacker->pev->netname), Name(v->Blade().dir),
		perfect ? ", just in time" : ""));
	v->BladeTold(H9BLADE_EV_JOLT, v->Blade().dir);
	// who cuts with his last strength, or with none, loses the blade to a guard that was just in time
	const bool weak = perfect && a != nullptr && (H9Blade_Spent(pAttacker) ||
		pAttacker->m_flMeleeBar <= (charged ? h9_blade_cost_charged.value : h9_blade_cost_quick.value) * Heavy(pAttacker));
	if (a != nullptr)
		a->BladeTold(H9BLADE_EV_STOPPED, a->Blade().dir);
	pAttacker->m_flWhiffLungeForce = 0.0f;
	v->m_flNextPrimaryAttack = V_max(v->m_flNextPrimaryAttack, 0.35f); // his answer, before the other can cut again
	if (a != nullptr)
	{
		a->m_flNextPrimaryAttack = 0.75f;
		a->m_flNextSecondaryAttack = 0.45f; // and in time to guard against it
		Lower(a, true);
	}
	else
		pAttacker->m_flNextAttack = 0.5f; // a knife's, as VictimKnifeHold has it
	pAttacker->UpdateMeleeBar(h9_blade_cost_blocked.value * Heavy(pAttacker));
	if (weak && pAttacker->IsAlive())
		Disarm(pAttacker);
	Took(pVictim, perfect, charged, helped);
}

// A knife's guard against a longer blade: on the side the cut comes from (a creature's blow: on any) it takes its share off the blow, by the two
// weapons' damage, and pays for it as any guard does. It parries nothing and stuns nobody, and what is left comes through.
float H9Blade_PastKnife(CBasePlayer* pVictim, CBaseEntity* pStriker, float damage)
{
	CTSGun* g = Gun(pVictim);
	if (!OnGuard(pVictim, g) || !Small(g->m_weaponType) || !Covers(pVictim, pStriker))
		return damage;
	CTSGun* a = pStriker->IsPlayer() ? Katana((CBasePlayer*)pStriker) : nullptr;
	if (a != nullptr && !GuardStops(g->Blade().dir, CutOf(a).dir, Either(pVictim)) && !(a->BladeSweeps() && SweepStops(g->Blade().dir)))
		return damage;
	const float his = get_weapon_info(TSW_KATANA)->flDamage > 0.0f ? get_weapon_info(TSW_KATANA)->flDamage : 45.0f;
	const float left = damage * V_min(V_max(1.0f - get_weapon_info((tsweapon_t)g->m_weaponType)->flDamage / his, 0.25f), 0.9f);
	const bool hard = a != nullptr ? CutOf(a).charged : fabsf(damage) >= kHardBlow, helped = (Of(pVictim).wish & WISH_AUTO) != 0;
	Clang(pStriker, pVictim, kBlades, 106, g->Blade().dir, false);
	Log(UTIL_VarArgs("blade: %s's knife takes a blow of %.0f down to %.0f\n", STRING(pVictim->pev->netname), fabsf(damage), fabsf(left)));
	g->BladeTold(H9BLADE_EV_JOLT, g->Blade().dir);
	Took(pVictim, !helped && JustInTime(pVictim, g), hard, helped, a != nullptr || hard ? 1.0f : V_max(fabsf(damage) / kHardBlow, 0.2f));
	return left;
}

// ---- Adventure: what msscript asks of the katana, found by these names (msscript/src/plugin/tsgame.cpp) --------------------------------
// There the club, the machete and the like are held as the katana.

extern "C" DLLEXPORT int H9Blade_On()
{
	return H9Blade_Here() ? 1 : 0;
}

// He holds an item as the katana: times the stamina it costs him to swing and to guard with it, a heavy club more, a light blade less. 0: he
// holds none, and a katana of his own is his to throw
extern "C" DLLEXPORT void H9Blade_Weight(edict_t* player, float times)
{
	CBasePlayer* p = player != nullptr ? (CBasePlayer*)CBaseEntity::Instance(player) : nullptr;
	if (p != nullptr && p->IsPlayer())
		Of(p).heavy = times > 0.0f ? V_min(V_max(times, 0.1f), 5.0f) : 0.0f;
}

// A monster's or a soldier's blow with a blade, a club or its claws: what is left of it, 0 when the guard of the one it is meant for takes it,
// less when he holds a knife up. From any side he
// faces, for a creature shows no direction. Just in time it is cheap, a hard blow is dear, and with no stamina left there is no guard.
extern "C" DLLEXPORT float H9Blade_Leaves(edict_t* player, edict_t* striker, float damage)
{
	CBaseEntity* by = striker != nullptr ? CBaseEntity::Instance(striker) : nullptr;
	CBasePlayer* p = player != nullptr ? (CBasePlayer*)CBaseEntity::Instance(player) : nullptr;
	if (by == nullptr || p == nullptr || !p->IsPlayer() || !(damage > 0.0f))
		return damage;
	CTSGun* g = Gun(p);
	if (!OnGuard(p, g) || !Covers(p, by))
		return damage;
	if (Small(g->m_weaponType))
		return H9Blade_PastKnife(p, by, damage);
	const bool hard = damage >= kHardBlow, helped = (Of(p).wish & WISH_AUTO) != 0;
	const bool perfect = !helped && JustInTime(p, g);
	Clang(by, p, kBlades, perfect ? 130 : 112, g->Blade().dir, perfect || hard);
	Log(UTIL_VarArgs("blade: %s blocks a creature's blow of %.0f%s\n", STRING(p->pev->netname), damage, perfect ? ", just in time" : ""));
	g->BladeTold(H9BLADE_EV_JOLT, g->Blade().dir);
	g->m_flNextPrimaryAttack = V_max(g->m_flNextPrimaryAttack, 0.35f);
	Took(p, perfect, hard, helped, hard ? 1.0f : V_max(damage / kHardBlow, 0.2f)); // a scratch costs less than a swordsman's cut
	return 0.0f;
}

bool H9Blade_Hold(CBasePlayer* pAttacker, CBasePlayer* pVictim)
{
	CTSGun *a = Gun(pAttacker), *v = Gun(pVictim);
	if (a == nullptr || v == nullptr)
		return false;
	const State mine = CutOf(a), his = v->Blade();
	if (his.phase == PHASE_STRIKE && Faces(pVictim, pAttacker))
	{
		float me, him;
		ClashTimes(mine.charge, his.charge, me, him);
		Clang(pAttacker, pVictim, kBlades, 100, mine.dir, true);
		Log(UTIL_VarArgs("blade: %s (%s, %d) and %s (%s, %d) clash\n", STRING(pAttacker->pev->netname), Name(mine.dir), mine.charge,
			STRING(pVictim->pev->netname), Name(his.dir), his.charge));
		CBasePlayer* const both[2] = {pAttacker, pVictim};
		CTSGun* const guns[2] = {a, v};
		const float after[2] = {me, him};
		for (int i = 0; i < 2; i++)
		{
			both[i]->m_flWhiffLungeForce = 0.0f;
			guns[i]->BladeTold(H9BLADE_EV_STOPPED, guns[i]->Blade().dir);
			Lower(guns[i], true);
			guns[i]->m_flNextPrimaryAttack = after[i];
			guns[i]->m_flNextSecondaryAttack = after[i] * 0.6f; // the later one can still guard against the earlier
			const bool was = Of(both[i]).spent;
			both[i]->UpdateMeleeBar(h9_blade_cost_clash.value * Heavy(both[i]));
			Of(both[i]).spent = was; // a clash alone takes nobody's katana
		}
		return true;
	}
	if (!OnGuard(pVictim, v) || Small(v->m_weaponType) || !Covers(pVictim, pAttacker) || !(GuardStops(his.dir, mine.dir, Either(pVictim)) || (a->BladeSweeps() && SweepStops(his.dir))))
		return false; // a knife only takes its share off it: H9Blade_PastKnife
	Blocked(pAttacker, a, pVictim, v, mine.charged);
	return true;
}

bool H9Blade_HoldKnife(CBasePlayer* pAttacker, CBasePlayer* pVictim)
{
	CTSGun* v = Gun(pVictim);
	if (!OnGuard(pVictim, v) || !Covers(pVictim, pAttacker))
		return false;
	Blocked(pAttacker, nullptr, pVictim, v, false);
	return true;
}

// A thrown blade has no side: a guard that faces it and came up just in time knocks it down, and it lies there as a weapon does that was struck from
// somebody's hands. A knife turns no katana.
bool H9Blade_Deflects(CBasePlayer* pVictim, CBaseEntity* thrown, int type)
{
	CTSGun* g = H9Blade_Here() ? Gun(pVictim) : nullptr;
	if (!OnGuard(pVictim, g) || !Covers(pVictim, thrown) || !JustInTime(pVictim, g) || (type == TSW_KATANA && Small(g->m_weaponType)))
		return false;
	Clang(thrown, pVictim, kBlades, 130, g->Blade().dir, true);
	Log(UTIL_VarArgs("blade: %s strikes a thrown blade down\n", STRING(pVictim->pev->netname)));
	g->BladeTold(H9BLADE_EV_JOLT, g->Blade().dir);
	Took(pVictim, true, false, false);
	TSItem status;
	status.owned = true;
	status.clip = 1;
	if (CTSWorldGun* gun = CTSWorldGun::CreateWeapon(nullptr, type, status))
	{
		const Vector back = thrown->pev->velocity.Length() > 0.0f ? thrown->pev->velocity.Normalize() * -1.0f : g_vecZero;
		gun->pev->groupinfo = thrown->pev->groupinfo != 0 ? thrown->pev->groupinfo : pVictim->pev->groupinfo;
		UTIL_SetOrigin(gun->pev, thrown->pev->origin + back * 8.0f);
		gun->pev->angles = g_vecZero;
		gun->pev->velocity = Vector(back.x * 70.0f, back.y * 70.0f, 140.0f);
		gun->pev->avelocity = Vector(0, RANDOM_FLOAT(-300, 300), RANDOM_FLOAT(-300, 300));
	}
	return true;
}

// ---- what the others see -------------------------------------------------------------------------------------------------------

int H9Blade_Shown(CBasePlayer* pPlayer)
{
	CTSGun* g = Gun(pPlayer);
	if (g == nullptr)
		return 0;
	const State s = g->Blade();
	if (!IsDir(s.dir))
		return 0;
	return s.phase == PHASE_CHARGE ? H9CA_BLADE_RAISE + s.dir - 1 : (s.phase == PHASE_GUARD ? H9CA_BLADE_GUARD + s.dir - 1 : 0);
}

bool H9Blade_Guards(CBasePlayer* pPlayer)
{
	CTSGun* g = Gun(pPlayer);
	return g != nullptr && g->Blade().phase == PHASE_GUARD;
}

// ---- the bots ------------------------------------------------------------------------------------------------------------------

// A thrown blade that will hit him within `eta` seconds, 0 for none. The blades in the air are looked up once a frame for all bots
static int Coming(CBasePlayer* p, float& eta)
{
	static int s_knives[16], s_count;
	static float s_at = -1.0f;
	if (s_at != gpGlobals->time)
	{
		s_at = gpGlobals->time;
		s_count = 0;
		for (CBaseEntity* k = nullptr; s_count < 16 && (k = UTIL_FindEntityByClassname(k, "knife")) != nullptr;)
			if (k->pev->velocity.Length() > 700.0f)
				s_knives[s_count++] = k->entindex();
	}
	for (int i = 0; i < s_count; i++)
	{
		CBaseEntity* k = CBaseEntity::Instance(INDEXENT(s_knives[i]));
		if (k == nullptr || TSKnifeThrower(k) == p->edict() || H9Instance_Apart(k->pev, p->pev))
			continue;
		const Vector to = p->pev->origin - k->pev->origin, v = k->pev->velocity;
		const float speed = v.Length();
		if (speed < 1.0f)
			continue;
		const float in = DotProduct(to, v) / (speed * speed);
		if (in <= 0.0f || in > 0.8f)
			continue;
		const Vector past = to - v * in;
		if (past.Length2D() > 34.0f || fabs(past.z) > 60.0f)
			continue;
		eta = V_max(in - 16.0f / speed, 0.0f);
		return s_knives[i];
	}
	return 0;
}

// A bot's program only presses attack, as it did for TS's katana. Here it gets a direction, lets go (soon or charged) and guards when
// a blade is raised at it: now and then on the wrong side, after a moment.
void H9Blade_Bot(CBasePlayer* p, const State& s, Input& in)
{
	Slot& t = Of(p);
	in.wish = 0;
	in.guard = false;
	in.toss = false;
	CTSGun* mine = Gun(p);

	float eta = 0.0f;
	const int flying = Coming(p, eta);
	if (flying != t.flying)
		t.catches = flying != 0 && RANDOM_LONG(0, 99) < (int)h9_blade_bot_catch.value;
	t.flying = flying;
	if (t.catches && s.phase != PHASE_STRIKE && p->m_flMeleeBar > 5.0f)
	{
		in.attack = s.phase == PHASE_CHARGE; // a raised cut stays up until it becomes the guard
		in.guard = eta <= 0.13f; // young enough to be a perfect one
		in.wish = DIR_OVER;
		return;
	}

	if (t.foe == 0 || mine == nullptr || s.phase == PHASE_STRIKE)
		t.toss = 0.0f;
	else if (t.toss > 0.0f)
	{
		t.toss -= in.dt;
		in.attack = false;
		in.guard = true;
		in.wish = DIR_OVER;
		in.toss = s.phase == PHASE_GUARD && t.toss < 0.4f;
		return;
	}
	else if (s.phase == PHASE_IDLE && t.foeAt > 160.0f && t.foeAt < 500.0f)
	{
		t.tossIn -= in.dt;
		if (t.tossIn <= 0.0f)
		{
			t.tossIn = 1.0f;
			if (RANDOM_LONG(0, 99) < (int)h9_blade_bot_throw.value)
			{
				t.toss = 0.8f; // the guard is up for the half of it, to be seen
				Log(UTIL_VarArgs("blade: %s is about to throw\n", STRING(p->pev->netname)));
			}
		}
	}

	// the guard that took a feint's place, for a moment
	if (t.feint > 0.0f)
	{
		t.feint = s.phase == PHASE_GUARD ? t.feint - in.dt : 0.0f;
		if (t.feint > 0.0f)
		{
			in.attack = false;
			in.guard = true;
			return;
		}
	}
	if (t.plan == PLAN_NONE)
	{
		// never two feints in a row, and after one more often a quick cut
		const int dice = RANDOM_LONG(0, 99), feints = t.feinted ? 0 : (int)h9_blade_bot_feint.value, quick = (int)h9_blade_bot_quick.value * (t.feinted ? 2 : 1);
		t.plan = dice < feints ? PLAN_FEINT : (dice < feints + quick ? PLAN_QUICK : PLAN_FULL);
	}
	if (s.phase != PHASE_CHARGE)
		t.hold = -1.0f;
	else if (t.hold < 0.0f)
	{
		if (t.plan == PLAN_FEINT && (t.foe == 0 || p->m_flMeleeBar < 45.0f))
			t.plan = PLAN_FULL;
		if (t.plan == PLAN_QUICK)
			t.hold = h9_blade_quick.value * RANDOM_FLOAT(0.3f, 0.85f);
		else
			t.hold = V_max(h9_blade_bot_windup.value, 0.05f) + (t.plan == PLAN_FEINT || RANDOM_LONG(0, 1) != 0 ? RANDOM_FLOAT(0.0f, 0.1f) : RANDOM_FLOAT(0.15f, 0.6f));
		Log(UTIL_VarArgs("blade: %s raises a %s\n", STRING(p->pev->netname), t.plan == PLAN_QUICK ? "quick cut" : (t.plan == PLAN_FEINT ? "feint" : "cut")));
		t.shows = t.plan == PLAN_FEINT;
		t.plan = PLAN_NONE;
		t.feinted = false;
	}
	if (s.phase == PHASE_CHARGE)
	{
		in.attack = s.t < t.hold || (t.foe != 0 && t.foeAt > FEET_CUT && s.t < 1.2f); // not let go before he is in reach
		if (t.shows && !in.attack)
		{
			t.shows = false;
			t.feinted = true;
			t.shown = s.dir;
			t.feint = RANDOM_FLOAT(0.1f, 0.22f);
			t.mood = MOOD_PRESS; // and the real one after it
			t.moodFor = 1.2f;
			in.attack = in.guard = true;
			return;
		}
	}
	else if (s.phase == PHASE_IDLE)
	{
		in.wish = RANDOM_LONG(DIR_LEFT, DIR_THRUST);
		if (t.feinted && in.wish == t.shown)
			in.wish = Opposite(t.shown);
	}

	int from = 0, dir = DIR_NONE;
	bool falls = false; // the cut is on its way
	float best = BOT_SEES;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBasePlayer* o = (CBasePlayer*)UTIL_PlayerByIndex(i);
		if (o == nullptr || o == p || o->pev->solid == SOLID_NOT || H9Instance_Apart(o->pev, p->pev))
			continue;
		CTSGun* g = Gun(o);
		const bool stabs = g != nullptr && Small(g->m_weaponType) && (o->pev->button & IN_ATTACK) != 0;
		if (g == nullptr || (!stabs && g->Blade().phase != PHASE_CHARGE && g->Blade().phase != PHASE_STRIKE))
			continue;
		const float d = (o->pev->origin - p->pev->origin).Length();
		if (stabs && d > 90.0f)
			continue;
		if (d >= best || !Faces(p, o) || !Faces(o, p) || g_pGameRules->PlayerRelationship(p, o) == GR_TEAMMATE)
			continue;
		best = d;
		from = stabs ? i + 100 * (1 + (int)(gpGlobals->time * 1.3f) % 1000) : i; // a knife has no raised blade to wait for: it thinks again now and then
		dir = stabs ? (int)DIR_LEFT : (int)g->Blade().dir;
		falls = stabs || g->Blade().phase == PHASE_STRIKE;
	}
	if (from != t.threat)
	{
		t.threat = from;
		t.answer = DIR_NONE;
		if (from != 0 && s.phase != PHASE_STRIKE && RANDOM_LONG(0, 99) < (from >= 100 ? 40 : 85) && p->m_flMeleeBar > 25.0f)
		{
			t.answer = RANDOM_LONG(0, 99) < (int)h9_blade_bot_parry.value ? Mirror(dir) : RANDOM_LONG(DIR_LEFT, DIR_THRUST);
			t.answerIn = RANDOM_FLOAT(0.12f, 0.3f);
			t.waits = from < 100 && RANDOM_LONG(0, 99) < (int)h9_blade_bot_perfect.value;
		}
	}
	if (from == 0 || t.answer == DIR_NONE)
		return;
	t.answerIn -= in.dt;
	if (t.waits)
	{
		if (!falls)
			return;
		t.waits = false;
		t.answerIn = RANDOM_FLOAT(0.01f, 0.07f); // h9_blade_strike's 0.15 is what it has
	}
	if (t.answerIn > 0.0f)
		return;
	in.guard = true;
	in.wish = t.answer;
	t.mood = MOOD_PRESS; // and then its own turn
	t.moodFor = 0.9f;
}
