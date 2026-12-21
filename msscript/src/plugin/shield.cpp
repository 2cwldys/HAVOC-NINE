// msscript: the players' shield in TS, on adventure maps (msscript_mode adventure, the adv_ maps). The numbers and the rules
// are src/character/shieldcore.cpp's (shield.h), which the harness shares; here is what the game adds:
//  - a monster's blow goes to the shield first (MSHost_PlayerTakeDamage, tsgame.cpp, after the armour's, the class's and the
//    barrier's parts): only what goes past it reaches TS's TakeDamage, and a blow the shield takes whole never reaches TS
//    (no pain, no armour lost);
//  - damage the plugin does not hand over (a fall, a trigger_hurt, TS's own weapons) goes to the health as TS gives it, and
//    puts the recharge back to its start as any blow does;
//  - the break: a spark sound everyone near hears; a game that draws the bar flashes it, any other is told in the middle of
//    the screen;
//  - a new life starts full; the Engineer's heal station and pulse fill it as they heal (abilities.cpp's Heal);
//  - the HUD: the user message MSShield (below) to a game that says _msshield 1 or more in its userinfo (H9's client from this
//    addition on; an unknown user message drops an old TS client). Sent when what it shows changes, at most every
//    SH_MIN_GAP, and again every SH_RESEND anyway;
//  - the feedback (the owner's: short and gritty, nothing that competes with TS's gunfire): a thin faint blue shell on the
//    model for a moment at a blow the shield takes (others see who still has one; any other look comes first: shield.h's
//    MSShieldGlow_), and at the break a small burst of sparks from the chest that others see (TE_SPARKS, under the effects'
//    budget). The shielded player's own cues (a crackle at a hit, a hum and a click for the recharge, the screen's edges at
//    the break and at low health) are the client's (reTS/cl_dll/ms/shieldbar.cpp), from MSShield alone; its sounds are
//    msscript/sounds/ (make_sounds.mjs), precached here so that a client downloads them;
//  - the console command msscript_shield (status, test, break, fill) for tests.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/classes.h"
#include "../character/shield.h"
#include "../host/msfx.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

CBaseEntity *MSHost_Entity(int idx);

#define SH_PROTOCOL 1	 // _msshield at least this: the client reads MSShield
#define SH_MIN_GAP 0.1f	 // seconds between two sends to one player at the least
#define SH_RESEND 5.0f	 // seconds between sends when nothing changed (the client stops drawing after 12 s without one)
#define SH_BREAK_SOUND "buttons/spark5.wav"
// The client's own cues (shieldbar_calc.h names them): precached so that a client downloads them, played by the client alone
static const char *const s_CueSounds[] = {"msscript/shield_hit1.wav", "msscript/shield_hit2.wav", "msscript/shield_hit3.wav",
	"msscript/shield_recharge.wav", "msscript/shield_full.wav"};
#define SH_SPARKS 2 // TE_SPARKS at the break: one at the chest, one a little to a side

// The message (the client's shieldbar_calc.h reads it)
enum
{
	SH_MSG_SHOW = 1, // short points, short most, byte flags, short points a second it comes back at, short tenths of a
					 // second until it starts to come back (0: coming back now, or full), byte the player's most health (the
					 // class's, for the client's low-health warning; a client before it reads the first 10 bytes only)
	SH_MSG_HIDE = 2, // nothing: no bar (dead, not an adventure map)
};
enum
{
	SH_FLAG_BROKEN = 1,		// emptied by a blow and not yet coming back
	SH_FLAG_RECHARGING = 2, // coming back now
};

struct shhud_t
{
	void *pBound;
	bool Shown;		// the HUD shows the bar
	int SentSig;	// what was last sent
	float LastSend; // and when
};
static shhud_t s_Hud[MAXPLAYERS + 1];
static msshieldglow_t s_Glow[MAXPLAYERS + 1];
static int s_MsgShield;
static bool s_Precached;

static CBasePlayer *ShPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static bool HudSupported(edict_t *pEdict)
{
	if (s_MsgShield <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msshield") : "";
	return psz && atoi(psz) >= SH_PROTOCOL;
}

static int Clamp(float v, int Lo, int Hi)
{
	int i = (int)(v + 0.5f);
	return i < Lo ? Lo : i > Hi ? Hi : i;
}

static void Hud(CBasePlayer *pPlayer, msshield_t *S, bool Force)
{
	int idx = pPlayer->entindex();
	edict_t *pEdict = pPlayer->edict();
	shhud_t &H = s_Hud[idx];
	if (H.pBound != (void *)pPlayer)
	{
		memset(&H, 0, sizeof(H));
		H.pBound = pPlayer;
		H.SentSig = -1;
	}
	if (!HudSupported(pEdict))
		return;
	float Now = gpGlobals->time;
	if (Now < H.LastSend) // a new map's clock
		H.LastSend = 0;
	if (!S)
	{
		if (H.Shown && Now >= H.LastSend + SH_MIN_GAP)
		{
			MESSAGE_BEGIN(MSG_ONE, s_MsgShield, NULL, pEdict);
			WRITE_BYTE(SH_MSG_HIDE);
			MESSAGE_END();
			H.Shown = false;
			H.LastSend = Now;
			H.SentSig = -1;
		}
		return;
	}
	int Points = Clamp(S->Points, 0, 30000), Max = Clamp(S->Max, 1, 30000);
	int Flags = (S->Broken ? SH_FLAG_BROKEN : 0) | (S->Recharging ? SH_FLAG_RECHARGING : 0);
	int Rate = Clamp(S->Rate, 0, 30000);
	int Wait = Clamp(MSShield_RechargeLeft(*S, Now) * 10, 0, 30000);
	int MaxHealth = Clamp(pPlayer->pev->max_health > 0 ? pPlayer->pev->max_health : 100, 1, 255);
	// what the client cannot work out by its own clock: a change of points other than the recharge's (the client runs the
	// recharge itself from the rate), the most, the flags, a new wait
	int Sig = Max * 7 + Flags * 131071 + (S->Recharging ? 0 : Points * 31) + (int)(S->LastHit * 10) * 3 + MaxHealth * 524287;
	bool Due = Force || !H.Shown || Sig != H.SentSig || Now >= H.LastSend + SH_RESEND;
	if (!Due || Now < H.LastSend + SH_MIN_GAP)
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgShield, NULL, pEdict);
	WRITE_BYTE(SH_MSG_SHOW);
	WRITE_SHORT(Points);
	WRITE_SHORT(Max);
	WRITE_BYTE(Flags);
	WRITE_SHORT(Rate);
	WRITE_SHORT(Wait);
	WRITE_BYTE(MaxHealth);
	MESSAGE_END();
	H.Shown = true;
	H.SentSig = Sig;
	H.LastSend = Now;
}

// The break's sparks from the chest, seen by everyone near (under the effects' temp entity budget)
static void BreakSparks(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	Vector Chest = pev->origin + pev->view_ofs * 0.45f;
	for (int i = 0; i < SH_SPARKS; i++)
	{
		if (!MSFx_TEAllowed(TE_SPARKS))
			return;
		Vector At = Chest;
		if (i)
			At = At + Vector(RANDOM_FLOAT(-6, 6), RANDOM_FLOAT(-6, 6), RANDOM_FLOAT(-4, 4));
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, At);
		WRITE_BYTE(TE_SPARKS);
		WRITE_COORD(At.x);
		WRITE_COORD(At.y);
		WRITE_COORD(At.z);
		MESSAGE_END();
	}
}

// A blow the shield took: the shell on the model for a moment (shield.h's rules: at most one every MSSHIELD_GLOW_GAP, and
// never over another look)
static int s_GlowsShown;
static void HitGlow(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	msshieldglow_t &G = s_Glow[idx];
	if (G.pBound != (void *)pPlayer)
	{
		memset(&G, 0, sizeof(G));
		G.pBound = pPlayer;
	}
	if (MSShieldGlow_Hit(G, *pPlayer->pev, gpGlobals->time))
		s_GlowsShown++;
}

// The break: heard and seen by everyone near; a player without the bar is told
static void Broke(CBasePlayer *pPlayer)
{
	edict_t *pEdict = pPlayer->edict();
	if (s_Precached)
		EMIT_SOUND_DYN2(pEdict, CHAN_STATIC, SH_BREAK_SOUND, 0.8f, ATTN_NORM, 0, 110);
	BreakSparks(pPlayer);
	if (!FBitSet(pEdict->v.flags, FL_FAKECLIENT) && !HudSupported(pEdict))
		CLIENT_PRINTF(pEdict, print_center, "Your shield is down\n");
	ALERT(at_console, "msscript: %s's shield is down\n", STRING(pPlayer->pev->netname));
}

//
// The plugin's calls (plugin.cpp)
//
// The worldspawn, while the engine takes registrations and precaches (after the map's mode is decided)
void MSShield_MapStart()
{
	s_MsgShield = REG_USER_MSG("MSShield", -1);
	memset(s_Hud, 0, sizeof(s_Hud));
	memset(s_Glow, 0, sizeof(s_Glow));
	s_GlowsShown = 0;
	MSShield_ForgetAll();
	s_Precached = false;
	if (MSHost_Mode() != MSMODE_ADVENTURE)
		return;
	PRECACHE_SOUND((char *)SH_BREAK_SOUND);
	for (int i = 0; i < ARRAYSIZE(s_CueSounds); i++)
		PRECACHE_SOUND((char *)s_CueSounds[i]);
	s_Precached = true;
}

// Every frame, after the monsters' (MSHost_Frame) and the classes' (classplay.cpp)
void MSShield_Think()
{
	if (!MSHost_Adventure())
		return;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = ShPlayer(idx);
		if (!pPlayer)
		{
			MSShield_Forget(idx);
			memset(&s_Hud[idx], 0, sizeof(shhud_t));
			memset(&s_Glow[idx], 0, sizeof(msshieldglow_t));
			continue;
		}
		MSShield_Update(pPlayer);
		msshield_t *S = MSShield_Of(pPlayer);
		if (s_Glow[idx].pBound == (void *)pPlayer)
			MSShieldGlow_Step(s_Glow[idx], *pPlayer->pev, gpGlobals->time); // the shell's end, the look given back
		bool Force = false;
		if (S && S->Events)
		{
			if (S->Events & MSSHIELD_EV_HIT)
				HitGlow(pPlayer);
			if (S->Events & MSSHIELD_EV_BROKE)
				Broke(pPlayer);
			Force = (S->Events & (MSSHIELD_EV_BROKE | MSSHIELD_EV_RECHARGE)) != 0;
			S->Events = 0;
		}
		Hud(pPlayer, S, Force);
	}
}

void MSShield_MapEnd()
{
	// a shell still on is given back (the player's edict stays for the next map)
	for (int idx = 1; idx <= MAXPLAYERS; idx++)
	{
		msshieldglow_t &G = s_Glow[idx];
		CBasePlayer *pPlayer = G.On ? ShPlayer(idx) : NULL;
		if (pPlayer && G.pBound == (void *)pPlayer)
			MSShieldGlow_Step(G, *pPlayer->pev, G.Until + 1);
	}
	MSShield_ForgetAll();
	memset(s_Hud, 0, sizeof(s_Hud));
	memset(s_Glow, 0, sizeof(s_Glow));
}

void MSShield_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	MSShield_Forget(idx);
	memset(&s_Hud[idx], 0, sizeof(shhud_t));
	memset(&s_Glow[idx], 0, sizeof(msshieldglow_t));
}

//
// msscript_shield [status|test|break <player|all>|fill <player|all>]
//
static void TestLine(bool Ok, const char *What, int &Fails)
{
	char Line[256];
	_snprintf(Line, sizeof(Line) - 1, "msscript_shield test: %s %s\n", Ok ? "PASS" : "FAIL", What);
	Line[sizeof(Line) - 1] = 0;
	SERVER_PRINT(Line);
	Fails += !Ok;
}

static bool Near(float a, float b) { return fabs(a - b) < 0.05f; }

// The rules on a clock of their own, PASS or FAIL a line (no map needed)
static void Test()
{
	int Fails = 0;
	for (int c = -1; c < MSCLASSES; c++)
	{
		msshield_t S;
		memset(&S, 0, sizeof(S));
		MSShield_Setup(S, c, 10.0f);
		const msshieldnums_t &N = MSShield_Nums(c);
		const char *Name = c < 0 ? "no class" : g_MSClasses[c].Name;
		TestLine(Near(S.Points, N.Max) && Near(S.Rate * N.FullTime, N.Max), UTIL_VarArgs("%s: full at %.0f, %.0f a second", Name, N.Max, S.Rate), Fails);
		float Past = MSShield_Take(S, 30, 10.0f);
		TestLine(Near(Past, 0) && Near(S.Points, N.Max - 30), UTIL_VarArgs("%s: a blow of 30 taken whole", Name), Fails);
		Past = MSShield_Take(S, N.Max, 10.5f);
		TestLine(Near(Past, 30) && S.Points == 0 && S.Broken && (S.Events & MSSHIELD_EV_BROKE), UTIL_VarArgs("%s: a blow past it breaks it and 30 goes on", Name), Fails);
		MSShield_Step(S, 10.5f + N.Delay - 0.1f);
		TestLine(S.Points == 0 && S.Broken && Near(MSShield_RechargeLeft(S, 10.5f + N.Delay - 0.1f), 0.1f), UTIL_VarArgs("%s: nothing back before %.1f s", Name, N.Delay), Fails);
		MSShield_Step(S, 10.5f + N.Delay + 0.2f);
		TestLine(S.Recharging && !S.Broken && Near(S.Points, S.Rate * 0.2f), UTIL_VarArgs("%s: coming back after %.1f s", Name, N.Delay), Fails);
		float Mid = S.Points;
		MSShield_Take(S, 1, 10.5f + N.Delay + 0.3f);
		MSShield_Step(S, 10.5f + N.Delay + 0.3f + N.Delay - 0.1f);
		TestLine(!S.Recharging && S.Points < Mid, UTIL_VarArgs("%s: a blow while it comes back stops it for %.1f s", Name, N.Delay), Fails);
		for (float t = 10.5f + 2 * N.Delay + 0.3f; t < 10.5f + 2 * N.Delay + 0.3f + N.FullTime + 0.2f; t += 0.05f)
			MSShield_Step(S, t);
		TestLine(Near(S.Points, S.Max) && !S.Recharging && (S.Events & MSSHIELD_EV_FULL), UTIL_VarArgs("%s: full again within %.1f s", Name, N.FullTime), Fails);
	}
	msshield_t S;
	memset(&S, 0, sizeof(S));
	MSShield_Setup(S, MSCLASS_HEAVY, 0);
	MSShield_Take(S, 1000, 1);
	MSShield_Step(S, 1 + S.Delay + 30); // a long gap: one step gives at most half a second
	TestLine(S.Points <= S.Rate * 0.5f + 0.01f, "a hitch in the frames is not a refill", Fails);
	const msshieldnums_t &H = MSShield_Nums(MSCLASS_HEAVY), &R = MSShield_Nums(MSCLASS_RECON), &E = MSShield_Nums(MSCLASS_ENGINEER);
	TestLine(H.Max > E.Max && E.Max > R.Max, "Heavy the largest, Recon the smallest", Fails);
	TestLine(H.Delay < E.Delay && H.Max / H.FullTime > E.Max / E.FullTime, "the Heavy's comes back sooner and faster", Fails);
	// Recovery: the armour's regen stat on an adventure map
	for (int c = -1; c < MSCLASSES; c++)
	{
		const msshieldnums_t &N = MSShield_Nums(c);
		const char *Name = c < 0 ? "no class" : g_MSClasses[c].Name;
		msshieldnums_t Z = MSShield_NumsWith(c, 0), Top = MSShield_NumsWith(c, 3), Over = MSShield_NumsWith(c, 9);
		TestLine(Near(Z.Delay, N.Delay) && Near(Z.FullTime, N.FullTime) && Near(Z.Max, N.Max), UTIL_VarArgs("%s: no recovery, the class's numbers", Name), Fails);
		TestLine(Near(Top.Delay, N.Delay - 1) && Near(N.FullTime / Top.FullTime, 1.4f) && Near(Top.Max, N.Max),
			UTIL_VarArgs("%s: recovery 3, back %.1f s after damage (not %.1f), full in %.2f s (not %.1f), the same %.0f points", Name, Top.Delay, N.Delay, Top.FullTime, N.FullTime, N.Max), Fails);
		TestLine(Near(Over.Delay, Top.Delay) && Near(Over.FullTime, Top.FullTime), UTIL_VarArgs("%s: recovery past 3 counts as 3", Name), Fails);
		msshield_t S;
		memset(&S, 0, sizeof(S));
		MSShield_Setup(S, c, 10.0f, 3);
		MSShield_Take(S, 1000, 10.0f);
		MSShield_Step(S, 10.0f + Top.Delay - 0.1f);
		bool Waited = S.Points == 0;
		MSShield_Step(S, 10.0f + Top.Delay + 0.2f);
		TestLine(Waited && S.Recharging && Near(S.Points, N.Max / Top.FullTime * 0.2f), UTIL_VarArgs("%s: with recovery 3 it comes back after %.1f s at %.0f a second", Name, Top.Delay, S.Rate), Fails);
		float Before = S.Points;
		MSShield_Recover(S, 0); // the armour taken off while it comes back
		TestLine(Near(S.Points, Before) && Near(S.Delay, N.Delay) && Near(S.Rate * N.FullTime, N.Max), UTIL_VarArgs("%s: armour off, the class's numbers again and the points kept", Name), Fails);
	}
	{
		float Sooner, Faster;
		MSShield_RecoveryParts(1.5f, Sooner, Faster);
		TestLine(Near(Sooner, 0.5f) && fabs(Faster - 20) < 0.1f, "recovery 1.5 (a Fine armour's best): 0.5 s sooner, 20% faster", Fails);
		msshieldnums_t H3 = MSShield_NumsWith(MSCLASS_HEAVY, 3);
		TestLine(H3.Delay >= 1.0f && H3.Delay < H.Delay, "the Heavy's best delay stays 1 s or more", Fails);
	}
	// The hit's glow: its time, its rate, the looks that come first, the look given back exactly
	{
		entvars_t v;
		memset(&v, 0, sizeof(v));
		v.renderamt = 255;
		v.rendercolor = Vector(1, 2, 3);
		entvars_t Plain = v;
		msshieldglow_t G;
		memset(&G, 0, sizeof(G));
		bool On = MSShieldGlow_Hit(G, v, 1.0f);
		TestLine(On && MSShieldGlow_Ours(v) && v.renderamt == MSSHIELD_GLOW_AMT, "glow: a blow puts the thin blue shell on", Fails);
		MSShieldGlow_Step(G, v, 1.0f + MSSHIELD_GLOW_TIME - 0.05f);
		bool Held = MSShieldGlow_Ours(v);
		MSShieldGlow_Step(G, v, 1.0f + MSSHIELD_GLOW_TIME + 0.01f);
		TestLine(Held && !memcmp(&v, &Plain, sizeof(v)) && !G.On, UTIL_VarArgs("glow: off after %.1f s, the look from before given back exactly", MSSHIELD_GLOW_TIME), Fails);
		TestLine(!MSShieldGlow_Hit(G, v, 1.0f + MSSHIELD_GLOW_GAP - 0.05f) && !memcmp(&v, &Plain, sizeof(v)), "glow: none again within the gap", Fails);
		TestLine(MSShieldGlow_Hit(G, v, 1.0f + MSSHIELD_GLOW_GAP + 0.01f), "glow: the next after the gap", Fails);
		float Until = G.Until;
		TestLine(!MSShieldGlow_Hit(G, v, 1.0f + MSSHIELD_GLOW_GAP + 0.1f) && G.Until == Until, "glow: a blow while it is on does not make it longer", Fails);
		// automatic fire: a blow every 0.05 s for 3 s, at most a few glows a second
		memset(&G, 0, sizeof(G));
		v = Plain;
		int Glows = 0;
		for (float t = 10.0f; t < 13.0f; t += 0.05f)
		{
			Glows += MSShieldGlow_Hit(G, v, t) ? 1 : 0;
			MSShieldGlow_Step(G, v, t + 0.025f);
		}
		TestLine(Glows >= 6 && Glows <= 11, UTIL_VarArgs("glow: %d in 3 s of blows every 0.05 s (at most %.1f a second)", Glows, 1 / MSSHIELD_GLOW_GAP), Fails);
		MSShieldGlow_Step(G, v, 20.0f);
		TestLine(!memcmp(&v, &Plain, sizeof(v)), "glow: after the blows, the look from before", Fails);
		// poison's green shell (effects.cpp's glow) comes first: no blue over it, its look untouched
		memset(&G, 0, sizeof(G));
		entvars_t Poison = Plain;
		Poison.renderfx = kRenderFxGlowShell;
		Poison.rendercolor = Vector(0, 255, 0);
		Poison.renderamt = 5;
		v = Poison;
		TestLine(!MSShieldGlow_Hit(G, v, 30.0f) && !memcmp(&v, &Poison, sizeof(v)), "glow: poison's green shell comes first", Fails);
		v = Plain;
		v.rendermode = kRenderTransAlpha;
		entvars_t Mode = v;
		TestLine(!MSShieldGlow_Hit(G, v, 31.0f) && !memcmp(&v, &Mode, sizeof(v)), "glow: a render mode comes first", Fails);
		// poison put on while ours is on: it saves ours and later gives it back; ours is taken off then, the plain look back
		memset(&G, 0, sizeof(G));
		v = Plain;
		MSShieldGlow_Hit(G, v, 40.0f);
		entvars_t SavedByPoison = v;
		v.renderfx = kRenderFxGlowShell;
		v.rendercolor = Vector(0, 255, 0);
		v.renderamt = 5;
		MSShieldGlow_Step(G, v, 40.05f);
		bool Green = v.rendercolor == Vector(0, 255, 0) && G.Orphan;
		MSShieldGlow_Step(G, v, 41.0f);
		Green = Green && v.rendercolor == Vector(0, 255, 0);
		bool NoneOver = !MSShieldGlow_Hit(G, v, 41.5f);
		v.renderfx = SavedByPoison.renderfx; // poison's end gives back what it found: ours
		v.rendercolor = SavedByPoison.rendercolor;
		v.renderamt = SavedByPoison.renderamt;
		MSShieldGlow_Step(G, v, 45.0f);
		TestLine(Green && NoneOver && !memcmp(&v, &Plain, sizeof(v)) && !G.On && !G.Orphan, "glow: another shell over ours keeps it; ours never stays after", Fails);
		// another that gives back a plain look: nothing left of ours, and the next blow glows again
		memset(&G, 0, sizeof(G));
		v = Plain;
		MSShieldGlow_Hit(G, v, 50.0f);
		v.renderfx = kRenderFxGlowShell;
		v.rendercolor = Vector(80, 160, 255); // the Engineer's barrier
		MSShieldGlow_Step(G, v, 50.1f);
		v = Plain;
		MSShieldGlow_Step(G, v, 51.0f);
		TestLine(!G.Orphan && MSShieldGlow_Hit(G, v, 51.0f), "glow: after another look ends plain, the next blow glows", Fails);
		TestLine(MSSHIELD_GLOW_AMT <= 6 && Vector(MSSHIELD_GLOW_R, MSSHIELD_GLOW_G, MSSHIELD_GLOW_B) != Vector(80, 160, 255), "glow: thin, and told apart from the barrier's", Fails);
	}
	SERVER_PRINT(UTIL_VarArgs("msscript_shield test: %s\n", Fails ? "FAILED" : "all passed"));
}

static void Cmd_Shield()
{
	const char *pszWhat = CMD_ARGC() >= 2 ? CMD_ARGV(1) : "status";
	if (!stricmp(pszWhat, "test"))
	{
		Test();
		return;
	}
	bool Break = !stricmp(pszWhat, "break"), Fill = !stricmp(pszWhat, "fill");
	if (!Break && !Fill && stricmp(pszWhat, "status"))
	{
		SERVER_PRINT("usage: msscript_shield [status|test|break <player index|all>|fill <player index|all>]\n");
		return;
	}
	const char *pszWho = CMD_ARGC() >= 3 ? CMD_ARGV(2) : "all";
	bool All = !stricmp(pszWho, "all");
	if (!Break && !Fill)
		SERVER_PRINT(UTIL_VarArgs("msscript: shield glows shown this map %d\n", s_GlowsShown));
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
	{
		if (!All && atoi(pszWho) != i)
			continue;
		CBasePlayer *pPlayer = ShPlayer(i);
		if (!pPlayer)
			continue;
		msshield_t *S = MSShield_Of(pPlayer);
		if (S && Break)
			MSShield_Take(*S, S->Points, gpGlobals->time); // the shield only: nothing goes on to the health
		else if (S && Fill)
			MSShield_Heal(pPlayer, S->Max);
		if (S)
			SERVER_PRINT(UTIL_VarArgs("msscript: #%d %s: shield %.0f of %.0f%s%s, back %.1f s after damage at %.0f a second; health %.0f of %.0f\n", i,
				STRING(pPlayer->pev->netname), S->Points, S->Max, S->Broken ? ", broken" : "", S->Recharging ? ", coming back" : "", S->Delay, S->Rate,
				pPlayer->pev->health, pPlayer->pev->max_health));
		else
			SERVER_PRINT(UTIL_VarArgs("msscript: #%d %s: no shield (dead, or not an adventure map)\n", i, STRING(pPlayer->pev->netname)));
	}
}

// Once, as the plugin attaches
void MSShield_Register()
{
	REG_SVR_COMMAND("msscript_shield", Cmd_Shield);
}
