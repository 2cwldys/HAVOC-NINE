// msscript: the players' shield, its numbers and its rules (shield.h). Host-free: the harness and the plugin share it.
#include "inc_weapondefs.h"
#include "Global.h"
#include "classes.h"
#include "shield.h"

//
// The numbers: the owner's to change, here and nowhere else
//
// Heavy the largest and the soonest back (its old regeneration once out of the fight became this), Recon the smallest,
// Engineer in between. A player without a class (an older character, the harness's) gets the last line.
static const msshieldnums_t s_Nums[MSCLASSES] = {
	{150, 3.0f, 2.0f}, // Heavy: 150 points, back 3 s after the last damage, full again in 2 s (75 a second)
	{70, 4.0f, 2.5f},  // Recon: 70, 4 s, 2.5 s (28 a second)
	{100, 4.0f, 2.5f}, // Engineer: 100, 4 s, 2.5 s (40 a second)
};
static const msshieldnums_t s_NoClass = {100, 4.0f, 2.5f};
// Recovery: a rolled armour's regen stat (rolls.h MSRSTAT_REGEN, 0.5 to 3 by tier, health a second on the other maps)
// makes the shield come back sooner and faster on an adventure map. Each point takes this much off the delay and adds
// this part to the rate; at the best roll (3) that is 1 s sooner and 40% faster (the Heavy's 3 s and 2 s become 2 s and
// 1.43 s, the Recon's 4 s and 2.5 s become 3 s and 1.79 s)
#define SHIELD_RECOVERY_MAX 3.0f	   // points that count at most (a Singular armour's best roll)
#define SHIELD_RECOVERY_DELAY 0.333f // seconds off the delay a point
#define SHIELD_RECOVERY_RATE 0.1333f // the rate's part more a point
#define SHIELD_MIN_DELAY 1.0f		   // the shortest delay whatever the recovery
#define SHIELD_MAX_STEP 0.5f // seconds of recharge one update gives at most (a hitch in the server's frames is not a refill)

const msshieldnums_t &MSShield_Nums(int Class) { return Class >= 0 && Class < MSCLASSES ? s_Nums[Class] : s_NoClass; }

void MSShield_RecoveryParts(float Recovery, float &Sooner, float &FasterPercent)
{
	float r = Recovery < 0 ? 0 : Recovery > SHIELD_RECOVERY_MAX ? SHIELD_RECOVERY_MAX : Recovery;
	Sooner = r * SHIELD_RECOVERY_DELAY;
	FasterPercent = r * SHIELD_RECOVERY_RATE * 100;
}

msshieldnums_t MSShield_NumsWith(int Class, float Recovery)
{
	msshieldnums_t N = MSShield_Nums(Class);
	float r = Recovery < 0 ? 0 : Recovery > SHIELD_RECOVERY_MAX ? SHIELD_RECOVERY_MAX : Recovery;
	if (r <= 0)
		return N;
	N.Delay -= r * SHIELD_RECOVERY_DELAY;
	if (N.Delay < SHIELD_MIN_DELAY)
		N.Delay = SHIELD_MIN_DELAY;
	N.FullTime /= 1.0f + r * SHIELD_RECOVERY_RATE;
	return N;
}

//
// The rules alone
//
void MSShield_Recover(msshield_t &S, float Recovery)
{
	msshieldnums_t N = MSShield_NumsWith(S.Class, Recovery);
	S.Recovery = Recovery;
	S.Delay = N.Delay;
	S.Rate = N.FullTime > 0 ? N.Max / N.FullTime : N.Max;
}

void MSShield_Setup(msshield_t &S, int Class, float Now, float Recovery)
{
	S.Class = Class;
	S.Max = S.Points = MSShield_Nums(Class).Max;
	MSShield_Recover(S, Recovery);
	S.Broken = S.Recharging = false;
	S.LastHit = -1000;
	S.LastStep = Now;
}

float MSShield_Take(msshield_t &S, float Damage, float Now)
{
	if (Damage <= 0)
		return 0;
	S.LastHit = Now; // any blow puts the recharge back to its start
	S.Recharging = false;
	if (S.Points <= 0)
		return Damage;
	float Took = Damage < S.Points ? Damage : S.Points;
	S.Points -= Took;
	S.Events |= MSSHIELD_EV_HIT;
	if (S.Points <= 0.001f)
	{
		S.Points = 0;
		S.Broken = true;
		S.Events |= MSSHIELD_EV_BROKE;
	}
	return Damage - Took;
}

float MSShield_RechargeLeft(const msshield_t &S, float Now)
{
	if (S.Points >= S.Max || S.Recharging)
		return 0;
	float Left = S.LastHit + S.Delay - Now;
	return Left > 0 ? Left : 0;
}

void MSShield_Step(msshield_t &S, float Now)
{
	float From = S.LastStep;
	S.LastStep = Now;
	if (Now < From) // the clock went back (a new map): start the count again
		From = Now;
	if (S.Points >= S.Max)
	{
		S.Points = S.Max;
		S.Recharging = false;
		return;
	}
	float Start = S.LastHit + S.Delay; // it comes back from here on
	if (Now < Start)
		return;
	if (From < Start)
		From = Start;
	if (Now - From > SHIELD_MAX_STEP)
		From = Now - SHIELD_MAX_STEP;
	if (!S.Recharging)
	{
		S.Recharging = true;
		S.Broken = false;
		S.Events |= MSSHIELD_EV_RECHARGE;
	}
	S.Points += S.Rate * (Now - From);
	if (S.Points >= S.Max)
	{
		S.Points = S.Max;
		S.Recharging = false;
		S.Events |= MSSHIELD_EV_FULL;
	}
}

//
// Per player
//
static msshield_t s_Shield[MAXPLAYERS + 1];

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

// The class whose numbers count: a loaded character's (as classplay.cpp's); -1 for none
static int ClassOf(CBasePlayer *pPlayer)
{
	return pPlayer->m_CharacterState == CHARSTATE_LOADED ? MSClass_Of(pPlayer) : MSCLASS_NONE;
}

static msshield_t *State(CBasePlayer *pPlayer)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	if (idx < 1 || idx > MAXPLAYERS)
		return NULL;
	msshield_t &S = s_Shield[idx];
	if (S.pBound != (void *)pPlayer)
	{
		memset(&S, 0, sizeof(S));
		S.pBound = pPlayer;
		S.Class = -2; // set up at the next update
	}
	return &S;
}

// Adventure maps only (msscript_mode adventure: the adv_ maps); roleplay and survival maps have no shield
static bool Shielded() { return MSHost_Mode() == MSMODE_ADVENTURE; }

msshield_t *MSShield_Of(CBasePlayer *pPlayer)
{
	if (!pPlayer || !Shielded())
		return NULL;
	msshield_t *S = State(pPlayer);
	return S && S->On ? S : NULL;
}

float MSShield_Absorb(CBasePlayer *pPlayer, float Damage)
{
	msshield_t *S = MSShield_Of(pPlayer);
	if (!S || !Alive(pPlayer))
		return Damage;
	MSShield_Step(*S, gpGlobals->time); // what came back up to this moment, before the blow takes its part
	return MSShield_Take(*S, Damage, gpGlobals->time);
}

void MSShield_Heal(CBasePlayer *pPlayer, float Amount)
{
	msshield_t *S = MSShield_Of(pPlayer);
	if (!S || Amount <= 0 || S->Points >= S->Max)
		return;
	S->Points = min(S->Max, S->Points + Amount);
	S->Broken = false;
	if (S->Points >= S->Max)
		S->Recharging = false;
}

void MSShield_Update(CBasePlayer *pPlayer)
{
	msshield_t *S = State(pPlayer);
	if (!S)
		return;
	float Now = gpGlobals->time;
	bool Living = Shielded() && Alive(pPlayer);
	int Class = ClassOf(pPlayer);
	if (Living && (!S->WasAlive || S->Class != Class))
	{
		// a new life (or a class chosen): full, with the class's numbers
		MSShield_Setup(*S, Class, Now, S->Recovery);
		S->LastHealth = pPlayer->pev->health;
	}
	S->WasAlive = Living;
	S->On = Living;
	if (!Living)
		return;
	// damage that went past the shield (a fall, the world's, TS's own) also puts the recharge back to its start
	if (pPlayer->pev->health < S->LastHealth - 0.01f)
	{
		MSShield_Step(*S, Now);
		S->LastHit = Now;
		S->Recharging = false;
	}
	S->LastHealth = pPlayer->pev->health;
	MSShield_Step(*S, Now);
}

void MSShield_SetRecovery(CBasePlayer *pPlayer, float Recovery)
{
	msshield_t *S = State(pPlayer);
	if (!S || fabs(S->Recovery - Recovery) < 0.001f)
		return;
	if (S->Class == -2)
		S->Recovery = Recovery; // not set up yet: the next update's setup takes it
	else
		MSShield_Recover(*S, Recovery);
}

void MSShield_Forget(int idx)
{
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_Shield[idx], 0, sizeof(msshield_t));
}

void MSShield_ForgetAll() { memset(s_Shield, 0, sizeof(s_Shield)); }

//
// The hit's glow (shield.h): the priority and the rate, on an entity's look alone
//
static const Vector s_GlowColor(MSSHIELD_GLOW_R, MSSHIELD_GLOW_G, MSSHIELD_GLOW_B);

bool MSShieldGlow_Ours(const entvars_t &v)
{
	return v.renderfx == kRenderFxGlowShell && v.rendercolor == s_GlowColor && (int)v.renderamt == MSSHIELD_GLOW_AMT;
}

static void GlowGiveBack(msshieldglow_t &G, entvars_t &v)
{
	v.renderfx = G.OldFx;
	v.rendermode = G.OldMode;
	v.renderamt = G.OldAmt;
	v.rendercolor = G.OldColor;
	G.On = G.Orphan = false;
}

void MSShieldGlow_Step(msshieldglow_t &G, entvars_t &v, float Now)
{
	if (G.LastStart > Now) // a new map's clock
		G.LastStart = G.Until = 0;
	if (G.On && !MSShieldGlow_Ours(v))
	{
		// another look took the entity while ours was on: it comes first; it may give ours back when it ends
		G.On = false;
		G.Orphan = true;
	}
	if (G.Orphan)
	{
		if (MSShieldGlow_Ours(v))
			GlowGiveBack(G, v); // ours given back by the other: the look from before ours
		else if (v.renderfx == kRenderFxNone)
			G.Orphan = false; // the other gave back a plain look: nothing of ours is left
		return;
	}
	if (G.On && Now >= G.Until)
		GlowGiveBack(G, v);
}

bool MSShieldGlow_Hit(msshieldglow_t &G, entvars_t &v, float Now)
{
	MSShieldGlow_Step(G, v, Now);
	if (G.On || G.Orphan)
		return false; // one at a time; it is not made longer by the next blow
	if (G.LastStart > 0 && Now - G.LastStart < MSSHIELD_GLOW_GAP)
		return false;
	if (v.renderfx != kRenderFxNone || v.rendermode != kRenderNormal)
		return false; // another look (poison's shell, the barrier, a script's glow, a render mode) comes first
	G.OldFx = v.renderfx;
	G.OldMode = v.rendermode;
	G.OldAmt = (int)v.renderamt;
	G.OldColor = v.rendercolor;
	v.renderfx = kRenderFxGlowShell;
	v.rendercolor = s_GlowColor;
	v.renderamt = MSSHIELD_GLOW_AMT;
	G.On = true;
	G.Until = Now + MSSHIELD_GLOW_TIME;
	G.LastStart = Now;
	return true;
}
