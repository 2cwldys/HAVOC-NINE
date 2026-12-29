// msscript: abilities, on adventure maps only and only for a player whose loaded character has a class. Three of them:
//  - the grenade, on a cooldown. Where the character's items are Apollo RP's (gearshare.cpp) every character has it, with a
//    class or without one, on adventure and on roleplay maps, and each throw takes an "M61 Grenade" out of the inventory.
//    Elsewhere it is every class's and costs nothing. A grenade he carries in his weapon slots (TS's grenade weapon) is thrown
//    first, his inventory's or his class's only when he carries none; on TS and match maps the command is the game's. Every
//    grenade is TS's own, as the item thrown by hand is (the game's quick throw, reTS h9_quickthrow.cpp: its fuse and blast,
//    shown on his model and in his view, from his hand), and hurts enemies only (h9_grenade_enemiesonly); our monsters take
//    the adventure grenade's damage from it (GrenadeBlast: Thermal, Classic's fire, which their takedmg weighs, MSHost_TypedDamage
//    in tsgame.cpp). With a game library that has no quick throw it is our own grenade in the TS M61's model, monsters only;
//  - the class ability, on a cooldown: the Heavy's barrier (a monster's blow cut for a few seconds, a blue shell on the
//    player), the Recon's burst (a dash and more speed for a few seconds, and every monster near is marked with an orange
//    shell everyone sees), the Engineer's heal station (TS's ammo pack on the ground, healing the players near it);
//  - the super, charged by damage done to monsters and by kills: the Heavy's shockwave (Shock damage, Classic's
//    lightning, and knockback around it), the Recon's precise shot (the next hit within a few seconds does several times the damage), the Engineer's pulse (every
//    living player near is healed to full; F's death rules have no downed state, so nobody is raised).
// Input: the console command ms_ability grenade|class|super (the client binds keys to it, abilityhud.cpp). Refusals say why.
// HUD: the user message MSAbil (below) to a game that says _msabil 1 or more in its userinfo (H9's client from this addition
// on; an unknown user message drops an old TS client).
//
// The numbers are the table just below: the owner's to change.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/classes.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
#include "gearshare.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

CBaseEntity *MSHost_Entity(int idx);
void MSShield_Heal(CBasePlayer *pPlayer, float Amount); // shield.h
float MSHost_TypedDamage(CBasePlayer *pBy, CMSMonster *pMonster, float flDamage, int bitsDamageType, const char *pszType); // tsgame.cpp
void MSGore_Blast(const Vector &At, float flDamage, float flInner, float flOuter); // gore.cpp

//
// The numbers
//
// The grenade
#define AB_GRENADE_COOLDOWN 12.0f // seconds between throws
#define AB_GRENADE_FUSE 2.0f	  // seconds from the throw to the blast
#define AB_GRENADE_SPEED 700.0f	  // units a second it leaves the hand at (the player's own speed is added)
#define AB_GRENADE_DAMAGE 140.0f  // to a monster within AB_GRENADE_INNER of the blast
#define AB_GRENADE_INNER 64.0f	  // full damage this near
#define AB_GRENADE_RADIUS 256.0f  // none past this; it falls off in a line between the two
// The class abilities' cooldowns
static const float s_ClassCooldown[MSCLASSES] = {25.0f, 18.0f, 30.0f}; // Heavy, Recon, Engineer
// Heavy: the barrier
#define AB_BARRIER_TIME 6.0f   // seconds it holds
#define AB_BARRIER_TAKEN 0.4f  // a monster's blow is multiplied by this meanwhile (60% cut), after armour and class
// Recon: the burst
#define AB_BURST_TIME 5.0f	   // seconds of the faster run
#define AB_BURST_SPEED 1.35f   // the move speed multiplied by this meanwhile (needs the hook in classplay.cpp)
#define AB_BURST_DASH 420.0f   // units a second of a push the way the player looks, at once
#define AB_MARK_RADIUS 900.0f  // monsters this near are marked
#define AB_MARK_TIME 10.0f	   // seconds a mark lasts
// Engineer: the heal station
#define AB_STATION_TIME 12.0f	// seconds it stands
#define AB_STATION_RADIUS 200.0f // players this near are healed
#define AB_STATION_HEAL 10.0f	// health a second to each
// The super's charge
#define AB_SUPER_FULL 2000.0f	// points to fill it: about 1.5 minutes of steady fighting
#define AB_SUPER_PER_DAMAGE 1.0f // points for each point of damage done to a monster (the grenade's included, the super's not)
#define AB_SUPER_PER_KILL 40.0f	 // points for each monster killed
// Heavy: the shockwave
#define AB_SHOCK_DAMAGE 160.0f // to a monster at its middle
#define AB_SHOCK_INNER 96.0f
#define AB_SHOCK_RADIUS 320.0f
#define AB_SHOCK_PUSH 520.0f // units a second a monster is thrown back at (scaled by its distance), and up
#define AB_SHOCK_LIFT 260.0f
// Recon: the precise shot
#define AB_PRECISE_TIME 6.0f // seconds the next hit has to land in
#define AB_PRECISE_MULT 6.0f // its damage multiplied by this
// Engineer: the pulse
#define AB_PULSE_RADIUS 700.0f // living players this near are healed to full

// The HUD's message (the client's abilityhud_calc.h reads it)
#define AB_PROTOCOL 1 // _msabil at least this: the client reads MSAbil
#define AB_PROTOCOL_CARRIED 2 // and this: the grenade alone, of a character without a class, and the count carried
#define AB_NO_CLASS 255 // the class byte of such a character: the other two meters are empty
enum
{
	AB_MSG_SHOW = 1, // byte class, then three meters (grenade, class ability, super), each: byte flags, short tenths left
					 // until ready, short tenths of the whole cooldown, byte charge (0 to 100, the super's), short tenths left
					 // of the running effect
	AB_MSG_HIDE = 2, // nothing: no meters (no class, not an adventure map)
};
enum
{
	AB_FLAG_READY = 1,	 // can be used now
	AB_FLAG_ACTIVE = 2,	 // its effect is running
	AB_FLAG_BLOCKED = 4, // the player cannot use anything now (dead)
	AB_FLAG_COUNTED = 8, // the grenade: the charge byte is how many are carried (0 to 100)
};
#define AB_RESEND 5.0f // seconds between sends when nothing changed

#define AB_GRENADES 32
#define AB_MARKS 64
#define AB_STATIONS 8

enum
{
	AB_GRENADE,
	AB_CLASS,
	AB_SUPER,
	AB_METERS
};

struct abstate_t
{
	void *pBound; // the stand-in this state is for: a new one (a player who joined) starts afresh
	int Class;	  // the class the state was made for: a new class starts afresh
	float Ready[2]; // the grenade and the class ability are ready again at
	float Charge;	// the super's points
	float BarrierUntil, BurstUntil, PreciseUntil;
	float PreciseHitAt; // a precise shot's hit: other hits in the same moment (a shotgun's pellets) get it too
	bool Shelled;		// the barrier's shell is on the player
	int SavedFx, SavedAmt;
	Vector SavedColor;
	bool Shown;		// the HUD shows the meters
	int SentSig;	// what was last sent
	float NextSend; // and when it is due again anyway
};
static abstate_t s_St[MAXPLAYERS + 1];

struct grenade_t
{
	edict_t *pEdict;
	void *pPrivate;
	int Owner;
	float BlowAt;
	Vector LastVel;
	float NextBounce;
};
static grenade_t s_Grenades[AB_GRENADES];

struct mark_t
{
	edict_t *pEdict;
	void *pMonster;
	float Until;
	int SavedFx, SavedAmt, SavedMode;
	Vector SavedColor;
};
static mark_t s_Marks[AB_MARKS];

struct station_t
{
	edict_t *pEdict;
	void *pPrivate;
	int Owner;
	float Until, NextTick;
};
static station_t s_Stations[AB_STATIONS];

static int s_MsgAbil, s_MsgShake, s_MsgFrags;
static int s_SprRing;
static bool s_Precached;

static const char *s_SndThrow = "weapons/gr_pull.wav";
static const char *s_SndBounce[4] = {"weapons/grenbounce1.wav", "weapons/grenbounce2.wav", "weapons/grenbounce3.wav", "weapons/grenbounce4.wav"};
static const char *s_SndBarrierOn = "cloak.wav", *s_SndBarrierOff = "uncloak.wav";
static const char *s_SndScan = "scan.wav";
static const char *s_SndHeal = "items/suitchargeok1.wav";
static const char *s_SndShock = "explo/explode3.wav";
static const char *s_SndArm = "weapons/insert-shell.wav";
static const char *s_SndPrecise = "player/headshot.wav";
static const char *s_ModelGrenade = "models/w_m61.mdl";
static const char *s_ModelStation = "models/ammopack.mdl";
static const char *s_SprRingName = "sprites/laserbeam.spr";

//
// Players
//
static CBasePlayer *AbPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

// The game's quick throw (reTS dlls/h9_quickthrow.h, copied below: change it only with reTS's): a grenade thrown with the weapon kept
// in the hands, TS's own grenade (CM61Grenade) as TS's hand throw throws it, his model's and his view's throw, the hand it leaves from.
// NULL with a game library that has none: the grenade then leaves from the eyes, unseen, as before
#define H9QUICKTHROW_API_VERSION 2
struct h9quickthrow_api_t
{
	int version;
	int (*ThrowCarried)(edict_t *player); // the TS grenade he carries: 1 thrown, 0 none carried, -1 not now
	int (*ThrowTS)(edict_t *player);       // TS's grenade from his hand, not from his weapons: 1, or -1 not now
	int (*Show)(edict_t *player, float *hand); // the look only, and where it leaves his hand: 1, or -1 not now
	// 2: when a TS grenade goes off, blast deals our damage to our creatures and TS's blast leaves those owns names alone
	void (*SetGrenadeHooks)(int (*blast)(edict_t *thrower, const float *at), int (*owns)(edict_t *ent));
};
static int GrenadeBlast(edict_t *pThrower, const float *pAt); // below: TS's grenade on our monsters
static int GrenadeOwns(edict_t *pEnt);
extern void *MSPlugin_GameFunction();							   // plugin.cpp
extern void *MSPlugin_ModuleFunction(const void *pAddress, const char *pszName); // win32.cpp
static const h9quickthrow_api_t *QuickThrow()
{
	static bool s_Asked;
	static const h9quickthrow_api_t *s_pGame;
	if (s_Asked)
		return s_pGame;
	void *pAddress = MSPlugin_GameFunction();
	if (!pAddress)
		return NULL;
	s_Asked = true;
	typedef const h9quickthrow_api_t *(*getinterface_f)(int);
	getinterface_f pfn = (getinterface_f)MSPlugin_ModuleFunction(pAddress, "H9QuickThrow_GetInterface");
	s_pGame = pfn ? pfn(H9QUICKTHROW_API_VERSION) : NULL;
	if (!s_pGame && pfn)
		s_pGame = pfn(1); // a game library of the first quick throw: no grenade hooks
	if (s_pGame && s_pGame->version >= 2)
		s_pGame->SetGrenadeHooks(GrenadeBlast, GrenadeOwns); // TS's grenade, by hand or by the key, gives our monsters the adventure's grenade damage
	ALERT(at_console, "msscript: the game's quick throw: %s\n", s_pGame ? "found" : "this game library has none");
	return s_pGame;
}

// The class that acts: a loaded character's on an adventure map (as classplay.cpp's)
static int ClassOf(CBasePlayer *pPlayer)
{
	if (!pPlayer || !MSHost_Adventure() || pPlayer->m_CharacterState != CHARSTATE_LOADED)
		return MSCLASS_NONE;
	return MSClass_Of(pPlayer);
}

// The player's state, made afresh for a new stand-in or a new class
static abstate_t *State(CBasePlayer *pPlayer)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	if (idx < 1 || idx > MAXPLAYERS)
		return NULL;
	abstate_t &St = s_St[idx];
	int Class = ClassOf(pPlayer);
	if (St.pBound != (void *)pPlayer || St.Class != Class)
	{
		bool Shown = St.pBound == (void *)pPlayer && St.Shown;
		memset(&St, 0, sizeof(St));
		St.pBound = pPlayer;
		St.Class = Class;
		St.Shown = Shown;
		St.SentSig = -1;
	}
	return &St;
}

static float Left(float Until) { return Until > gpGlobals->time ? Until - gpGlobals->time : 0; }

//
// Effects
//
static void Sound(edict_t *pEdict, int Chan, const char *pszSound, float Vol = 1.0f)
{
	if (s_Precached)
		EMIT_SOUND_DYN2(pEdict, Chan, pszSound, Vol, ATTN_NORM, 0, PITCH_NORM);
}

static void Light(const Vector &At, int Radius, int r, int g, int b, int Life, int Decay)
{
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, At);
	WRITE_BYTE(TE_DLIGHT);
	WRITE_COORD(At.x);
	WRITE_COORD(At.y);
	WRITE_COORD(At.z);
	WRITE_BYTE(Radius); // tens of units
	WRITE_BYTE(r);
	WRITE_BYTE(g);
	WRITE_BYTE(b);
	WRITE_BYTE(Life); // tenths
	WRITE_BYTE(Decay);
	MESSAGE_END();
}

// A ring that grows to Radius on the ground
static void Ring(const Vector &At, float Radius, int r, int g, int b, int Life)
{
	if (!s_SprRing)
		return;
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, At);
	WRITE_BYTE(TE_BEAMCYLINDER);
	WRITE_COORD(At.x);
	WRITE_COORD(At.y);
	WRITE_COORD(At.z);
	WRITE_COORD(At.x);
	WRITE_COORD(At.y);
	WRITE_COORD(At.z + Radius);
	WRITE_SHORT(s_SprRing);
	WRITE_BYTE(0);	  // first frame
	WRITE_BYTE(0);	  // frame rate
	WRITE_BYTE(Life); // tenths
	WRITE_BYTE(16);	  // width
	WRITE_BYTE(0);	  // noise
	WRITE_BYTE(r);
	WRITE_BYTE(g);
	WRITE_BYTE(b);
	WRITE_BYTE(200); // brightness
	WRITE_BYTE(0);	 // speed
	MESSAGE_END();
}

// The engine's ScreenShake to the players near (HL's UTIL_ScreenShake, which the plugin's Classic copy does not have)
static void Shake(const Vector &At, float Amplitude, float Duration, float Radius)
{
	if (!s_MsgShake)
		s_MsgShake = GET_USER_MSG_ID(PLID, "ScreenShake", NULL);
	if (s_MsgShake <= 0)
		return;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT) || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
			continue;
		float Dist = (pEdict->v.origin - At).Length();
		if (Dist > Radius)
			continue;
		float Amp = Amplitude * (1 - Dist / Radius);
		MESSAGE_BEGIN(MSG_ONE, s_MsgShake, NULL, pEdict);
		WRITE_SHORT((int)min(65535.0f, Amp * (1 << 12)));
		WRITE_SHORT((int)min(65535.0f, Duration * (1 << 12)));
		WRITE_SHORT((int)min(65535.0f, 80.0f * (1 << 8))); // frequency
		MESSAGE_END();
	}
}

// TS's own explosion on the clients: its TSFrags message, material 1 (reTS's TSExplosion; the client's TSP_Explosion draws
// the fireball and debris and plays explo/explode*.wav), the size TS's grenade gives it
static void TSBoom(const Vector &At)
{
	if (!s_MsgFrags)
		s_MsgFrags = GET_USER_MSG_ID(PLID, "TSFrags", NULL);
	if (s_MsgFrags <= 0)
	{
		Light(At, 30, 255, 160, 60, 5, 60);
		return;
	}
	MESSAGE_BEGIN(MSG_PAS, s_MsgFrags, At);
	WRITE_COORD(At.x);
	WRITE_COORD(At.y);
	WRITE_COORD(At.z);
	WRITE_COORD(110); // TS's M61
	WRITE_COORD(0);
	WRITE_COORD(0);
	WRITE_BYTE(1);
	// a coordinate holds 4096 units: farther out three bytes more say how many times that each is past it, as mp.dll's own message has them
	int Past[3];
	bool Far = false;
	for (int i = 0; i < 3; i++)
	{
		const int Eighths = (int)(At[i] * 8), Kept = (Eighths & 32767) - (Eighths < 0 ? 32768 : 0);
		Past[i] = (Eighths - Kept) / 32768;
		Far = Far || Past[i];
	}
	for (int i = 0; i < 3 && Far; i++)
		WRITE_CHAR(Past[i]);
	MESSAGE_END();
}

// A shell on an entity's model (kRenderFxGlowShell), its old look kept to give back
static void ShellOn(entvars_t *pev, int r, int g, int b, int Amt)
{
	pev->renderfx = kRenderFxGlowShell;
	pev->rendercolor = Vector(r, g, b);
	pev->renderamt = Amt;
}

//
// Damage to monsters
//
static void ChargeSuper(CBasePlayer *pPlayer, float Points);

// Damage around a point to every living monster in reach and in sight of it, full within Inner, falling in a line to
// MinPart of it at Outer; Push throws them out from it. The player is the attacker (the kill and its rewards are theirs).
// The damage is of Classic's type pszType (fire: Thermal, lightning: Shock), which each monster's takedmg weighs, and it
// shows in the player's hit log (MSHost_TypedDamage, tsgame.cpp). Returns the monsters hit
static int Blast(CBasePlayer *pBy, const Vector &At, float Damage, float Inner, float Outer, float MinPart, float Push, float Lift, bool Charges, const char *pszType)
{
	int Hit = 0;
	for (int i = gpGlobals->maxClients + 1; i < MSHOST_MAX_ENTS && i < gpGlobals->maxEntities; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || !pEnt->pev->takedamage || INDEXENT(i)->free)
			continue;
		entvars_t *pev = pEnt->pev;
		Vector Middle = pev->origin + (pev->mins + pev->maxs) * 0.5f;
		float Dist = (Middle - At).Length();
		if (Dist > Outer)
			continue;
		TraceResult tr;
		UTIL_TraceLine(At, Middle, ignore_monsters, NULL, &tr);
		if (tr.flFraction < 1.0f && !tr.fStartSolid)
			continue; // a wall between
		float Part = Dist <= Inner ? 1.0f : 1.0f - (1.0f - MinPart) * (Dist - Inner) / max(1.0f, Outer - Inner);
		float Dmg = Damage * Part;
		float HPBefore = pev->health;
		MSHost_TypedDamage(pBy, (CMSMonster *)pEnt, Dmg, DMG_BLAST, pszType);
		float Dealt = max(0.0f, HPBefore - max(0.0f, pev->health));
		if (Charges && Dealt > 0)
			ChargeSuper(pBy, Dealt * AB_SUPER_PER_DAMAGE);
		Hit++;
		if (Push > 0 && pEnt->IsAlive())
		{
			Vector Away = Middle - At;
			Away.z = 0;
			Away = Away.Length() > 1 ? Away.Normalize() : Vector(0, 0, 0);
			float Strength = Part;
			pev->velocity = pev->velocity + Away * (Push * Strength) + Vector(0, 0, Lift * Strength);
			pev->flags &= ~FL_ONGROUND;
		}
	}
	return Hit;
}

// TS's grenade going off, thrown by hand or by the key (the game's SetGrenadeHooks), on an adventure or a roleplay map: our monsters take
// the adventure grenade's damage (Thermal, full within AB_GRENADE_INNER, none past AB_GRENADE_RADIUS, the super charged) and TS's own
// blast leaves them alone; the players it hurts are enemies only (the game's h9_grenade_enemiesonly: not the thrower, his team or his
// squad). Elsewhere (a survival map, TS's) TS's own blast, for everything
#define H9QT_BLAST_CREATURES 1	 // reTS h9_quickthrow.h: we dealt our creatures' damage
#define H9QT_BLAST_ENEMIESONLY 2 // and this map's grenades hurt enemies only
static bool GrenadeMap() { return MSHost_Mode() == MSMODE_ADVENTURE || MSHost_Mode() == MSMODE_RP; }
static int GrenadeBlast(edict_t *pThrower, const float *pAt)
{
	if (!GrenadeMap() || !pAt)
		return 0;
	CBasePlayer *pBy = pThrower ? AbPlayer(ENTINDEX(pThrower)) : NULL;
	int Hit = pBy ? Blast(pBy, Vector(pAt[0], pAt[1], pAt[2]), AB_GRENADE_DAMAGE, AB_GRENADE_INNER, AB_GRENADE_RADIUS, 0.0f, 0, 0, true, "fire") : 0;
	if (Hit)
		ALERT(at_console, "msscript: %s's grenade went off, %d monster(s) hit\n", STRING(pBy->pev->netname), Hit);
	return H9QT_BLAST_CREATURES | H9QT_BLAST_ENEMIESONLY;
}
static int GrenadeOwns(edict_t *pEnt)
{
	if (!GrenadeMap() || !pEnt || pEnt->free)
		return 0;
	CBaseEntity *pOurs = MSHost_Entity(ENTINDEX(pEnt));
	return pOurs && pOurs->IsMSMonster() && !pOurs->IsPlayer() ? 1 : 0;
}

// A roleplay map: a grenade hurts the players near as well, the thrower too, as far as TS's rules let him
static void BlastPlayers(edict_t *pGrenade, CBasePlayer *pBy, const Vector &At)
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		if (!pEdict || pEdict->free || !FBitSet(pEdict->v.flags, FL_CLIENT) || pEdict->v.deadflag != DEAD_NO || pEdict->v.health <= 0 || !pEdict->v.takedamage || pEdict->v.iuser1)
			continue;
		Vector Middle = pEdict->v.origin;
		float Dist = (Middle - At).Length();
		if (Dist >= AB_GRENADE_RADIUS)
			continue;
		TraceResult tr;
		UTIL_TraceLine(At, Middle, ignore_monsters, pGrenade, &tr);
		if (tr.flFraction < 1.0f && !tr.fStartSolid)
			continue; // a wall between
		float Part = Dist <= AB_GRENADE_INNER ? 1.0f : 1.0f - (Dist - AB_GRENADE_INNER) / (AB_GRENADE_RADIUS - AB_GRENADE_INNER);
		MSHost_PlayerHurt(pEdict, &pGrenade->v, pBy ? pBy->pev : &INDEXENT(0)->v, AB_GRENADE_DAMAGE * Part, DMG_BLAST);
	}
}

//
// The grenade
//
static bool GrenadeGone(grenade_t &g) { return !g.pEdict || g.pEdict->free || g.pEdict->pvPrivateData != g.pPrivate || (g.pEdict->v.flags & FL_KILLME); }

static bool Throw(CBasePlayer *pPlayer)
{
	// TS's own grenade, as the M61 Grenade the inventory hands him throws by hand, on every map of ours: its fuse and blast, enemies
	// only, our monsters by the adventure's damage (GrenadeBlast). Our own grenade below only with a game library that has no quick throw
	const h9quickthrow_api_t *pQT = QuickThrow();
	if (pQT)
		return pQT->ThrowTS(pPlayer->edict()) > 0;
	grenade_t *g = NULL;
	for (int i = 0; i < AB_GRENADES && !g; i++)
		if (GrenadeGone(s_Grenades[i]))
			g = &s_Grenades[i];
	if (!g)
		return false;
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict))
		return false;
	entvars_t *pev = pPlayer->pev;
	// HL's hand grenade's throw: the aim raised ten degrees, less toward straight up or down
	Vector Aim = pev->v_angle;
	Aim.x = Aim.x < 0 ? -10 + Aim.x * (80.0f / 90.0f) : -10 + Aim.x * (100.0f / 90.0f);
	UTIL_MakeVectors(Aim);
	Vector Eyes = pev->origin + pev->view_ofs;
	Vector Start = Eyes + gpGlobals->v_forward * 16;
	TraceResult tr;
	UTIL_TraceLine(Eyes, Start, ignore_monsters, pPlayer->edict(), &tr);
	if (tr.flFraction < 1.0f)
		Start = Eyes; // against a wall: from the eyes
	float Hand[3];
	bool Shown = pQT && pQT->Show(pPlayer->edict(), Hand) > 0; // his model's and his view's throw, and the pin heard
	if (Shown)
		Start = Vector(Hand[0], Hand[1], Hand[2]);
	UTIL_MakeVectors(Aim); // Show made its own
	pEdict->v.classname = ALLOC_STRING("msscript_grenade");
	SET_MODEL(pEdict, s_ModelGrenade);
	pEdict->v.movetype = MOVETYPE_BOUNCE;
	pEdict->v.solid = SOLID_BBOX;
	pEdict->v.gravity = 0.75f;
	pEdict->v.friction = 0.8f;
	pEdict->v.takedamage = DAMAGE_NO;
	pEdict->v.owner = pPlayer->edict(); // it passes through the thrower
	pEdict->v.velocity = gpGlobals->v_forward * AB_GRENADE_SPEED + pev->velocity;
	pEdict->v.avelocity = Vector(RANDOM_FLOAT(-400, -200), RANDOM_FLOAT(-100, 100), 0);
	pEdict->v.angles = Vector(0, pev->v_angle.y, 0);
	SET_SIZE(pEdict, Vector(0, 0, 0), Vector(0, 0, 0));
	SET_ORIGIN(pEdict, Start);
	g->pEdict = pEdict;
	g->pPrivate = pEdict->pvPrivateData;
	g->Owner = pPlayer->entindex();
	g->BlowAt = gpGlobals->time + AB_GRENADE_FUSE;
	g->LastVel = pEdict->v.velocity;
	g->NextBounce = 0;
	if (!Shown)
		Sound(pPlayer->edict(), CHAN_WEAPON, s_SndThrow, 0.8f);
	return true;
}

static void GrenadesThink()
{
	for (int i = 0; i < AB_GRENADES; i++)
	{
		grenade_t &g = s_Grenades[i];
		if (!g.pEdict)
			continue;
		if (GrenadeGone(g))
		{
			g.pEdict = NULL;
			continue;
		}
		entvars_t *pev = &g.pEdict->v;
		// A bounce: the velocity turned (the engine's own bounce), heard as TS's grenade is
		Vector Vel = pev->velocity;
		if (DotProduct(Vel, g.LastVel) < 0.5f * g.LastVel.Length() * Vel.Length() && g.LastVel.Length() > 80 && gpGlobals->time >= g.NextBounce)
		{
			Sound(g.pEdict, CHAN_VOICE, s_SndBounce[RANDOM_LONG(0, 3)], 0.5f);
			g.NextBounce = gpGlobals->time + 0.15f;
		}
		g.LastVel = Vel;
		if (gpGlobals->time < g.BlowAt)
			continue;
		Vector At = pev->origin + Vector(0, 0, 8);
		CBasePlayer *pBy = AbPlayer(g.Owner);
		TSBoom(At);
		Shake(At, 8.0f, 1.0f, AB_GRENADE_RADIUS * 2);
		MSGore_Blast(At, AB_GRENADE_DAMAGE, AB_GRENADE_INNER, AB_GRENADE_RADIUS);
		int Hit = pBy ? Blast(pBy, At, AB_GRENADE_DAMAGE, AB_GRENADE_INNER, AB_GRENADE_RADIUS, 0.0f, 0, 0, true, "fire") : 0;
		if (MSHost_Mode() == MSMODE_RP)
			BlastPlayers(g.pEdict, pBy, At);
		ALERT(at_console, "msscript: %s's grenade went off, %d monster(s) hit\n", pBy ? STRING(pBy->pev->netname) : "?", Hit);
		pev->flags |= FL_KILLME;
		g.pEdict = NULL;
	}
}

//
// Marks (the Recon's ability): an orange shell on each monster near, its own look back after
//
static void Mark(CBaseEntity *pEnt, float Until)
{
	mark_t *m = NULL;
	for (int i = 0; i < AB_MARKS && !m; i++)
		if (s_Marks[i].pEdict == pEnt->edict() && s_Marks[i].pMonster == (void *)pEnt)
			m = &s_Marks[i];
	if (m)
	{
		m->Until = max(m->Until, Until); // marked again: it lasts longer
		return;
	}
	for (int i = 0; i < AB_MARKS && !m; i++)
		if (!s_Marks[i].pEdict)
			m = &s_Marks[i];
	if (!m)
		return;
	entvars_t *pev = pEnt->pev;
	m->pEdict = pEnt->edict();
	m->pMonster = pEnt;
	m->Until = Until;
	m->SavedFx = pev->renderfx;
	m->SavedAmt = (int)pev->renderamt;
	m->SavedMode = pev->rendermode;
	m->SavedColor = pev->rendercolor;
	ShellOn(pev, 255, 140, 0, 20);
}

static void MarksThink(bool All)
{
	for (int i = 0; i < AB_MARKS; i++)
	{
		mark_t &m = s_Marks[i];
		if (!m.pEdict)
			continue;
		CBaseEntity *pEnt = MSHost_Entity(ENTINDEX(m.pEdict));
		bool Same = pEnt == (CBaseEntity *)m.pMonster && !m.pEdict->free;
		if (Same && !All && gpGlobals->time < m.Until && pEnt->IsAlive())
			continue;
		if (Same && m.pEdict->v.renderfx == kRenderFxGlowShell)
		{
			// its own look back, unless its script has given it another meanwhile
			m.pEdict->v.renderfx = m.SavedFx;
			m.pEdict->v.renderamt = m.SavedAmt;
			m.pEdict->v.rendermode = m.SavedMode;
			m.pEdict->v.rendercolor = m.SavedColor;
		}
		m.pEdict = NULL;
	}
}

//
// Heal stations (the Engineer's ability)
//
static bool StationGone(station_t &s) { return !s.pEdict || s.pEdict->free || s.pEdict->pvPrivateData != s.pPrivate || (s.pEdict->v.flags & FL_KILLME); }

static void Heal(CBasePlayer *pPlayer, float Amount)
{
	entvars_t *pev = pPlayer->pev;
	float Max = pev->max_health > 0 ? pev->max_health : 100;
	if (pev->health < Max)
		pev->health = min(Max, pev->health + Amount);
	MSShield_Heal(pPlayer, Amount); // the shield fills as well (shield.cpp)
}

static void Deploy(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	station_t *s = NULL;
	for (int i = 0; i < AB_STATIONS; i++)
		if (s_Stations[i].pEdict && s_Stations[i].Owner == idx && !StationGone(s_Stations[i]))
		{
			s_Stations[i].pEdict->v.flags |= FL_KILLME; // one station a player: the old one goes
			s_Stations[i].pEdict = NULL;
		}
	for (int i = 0; i < AB_STATIONS && !s; i++)
		if (!s_Stations[i].pEdict || StationGone(s_Stations[i]))
			s = &s_Stations[i];
	if (!s)
		return;
	edict_t *pEdict = CREATE_NAMED_ENTITY(ALLOC_STRING("info_target"));
	if (FNullEnt(pEdict))
		return;
	entvars_t *pev = pPlayer->pev;
	// on the floor a little in front of the player
	UTIL_MakeVectors(Vector(0, pev->v_angle.y, 0));
	Vector Eyes = pev->origin + pev->view_ofs;
	TraceResult tr;
	UTIL_TraceLine(Eyes, Eyes + gpGlobals->v_forward * 40, ignore_monsters, pPlayer->edict(), &tr);
	Vector Spot = tr.vecEndPos - gpGlobals->v_forward * 8;
	pEdict->v.classname = ALLOC_STRING("msscript_station");
	SET_MODEL(pEdict, s_ModelStation);
	pEdict->v.movetype = MOVETYPE_TOSS;
	pEdict->v.solid = SOLID_NOT;
	pEdict->v.takedamage = DAMAGE_NO;
	pEdict->v.angles = Vector(0, pev->v_angle.y, 0);
	ShellOn(&pEdict->v, 60, 255, 90, 8);
	SET_SIZE(pEdict, Vector(-8, -8, 0), Vector(8, 8, 8));
	SET_ORIGIN(pEdict, Spot);
	s->pEdict = pEdict;
	s->pPrivate = pEdict->pvPrivateData;
	s->Owner = idx;
	s->Until = gpGlobals->time + AB_STATION_TIME;
	s->NextTick = gpGlobals->time + 0.5f;
	Sound(pEdict, CHAN_ITEM, s_SndHeal);
}

static void StationsThink()
{
	for (int i = 0; i < AB_STATIONS; i++)
	{
		station_t &s = s_Stations[i];
		if (!s.pEdict)
			continue;
		if (StationGone(s))
		{
			s.pEdict = NULL;
			continue;
		}
		if (gpGlobals->time >= s.Until)
		{
			s.pEdict->v.flags |= FL_KILLME;
			s.pEdict = NULL;
			continue;
		}
		if (gpGlobals->time < s.NextTick)
			continue;
		s.NextTick = gpGlobals->time + 1.0f;
		Vector At = s.pEdict->v.origin;
		Ring(At + Vector(0, 0, 4), AB_STATION_RADIUS, 60, 255, 90, 8);
		for (int p = 1; p <= gpGlobals->maxClients && p <= MAXPLAYERS; p++)
		{
			CBasePlayer *pPlayer = AbPlayer(p);
			if (pPlayer && Alive(pPlayer) && (pPlayer->pev->origin - At).Length() <= AB_STATION_RADIUS)
				Heal(pPlayer, AB_STATION_HEAL);
		}
	}
}

//
// The super
//
static void ChargeSuper(CBasePlayer *pPlayer, float Points)
{
	abstate_t *St = State(pPlayer);
	if (!St || St->Class < 0 || Points <= 0)
		return;
	St->Charge = min(AB_SUPER_FULL, St->Charge + Points);
}

static void Shockwave(CBasePlayer *pPlayer)
{
	Vector At = pPlayer->pev->origin;
	Ring(At - Vector(0, 0, 16), AB_SHOCK_RADIUS, 120, 180, 255, 5);
	Ring(At - Vector(0, 0, 8), AB_SHOCK_RADIUS * 0.6f, 200, 220, 255, 4);
	Light(At, 30, 140, 190, 255, 4, 80);
	Shake(At, 10.0f, 1.0f, AB_SHOCK_RADIUS * 2);
	Sound(pPlayer->edict(), CHAN_STATIC, s_SndShock);
	MSGore_Blast(At, AB_SHOCK_DAMAGE, AB_SHOCK_INNER, AB_SHOCK_RADIUS);
	int Hit = Blast(pPlayer, At, AB_SHOCK_DAMAGE, AB_SHOCK_INNER, AB_SHOCK_RADIUS, 0.3f, AB_SHOCK_PUSH, AB_SHOCK_LIFT, false, "lightning");
	ALERT(at_console, "msscript: %s's shockwave, %d monster(s) hit\n", STRING(pPlayer->pev->netname), Hit);
}

static void Pulse(CBasePlayer *pPlayer)
{
	Vector At = pPlayer->pev->origin;
	Ring(At - Vector(0, 0, 16), AB_PULSE_RADIUS, 60, 255, 90, 7);
	Light(At, 40, 60, 255, 90, 6, 60);
	Sound(pPlayer->edict(), CHAN_STATIC, s_SndHeal);
	int Healed = 0;
	for (int p = 1; p <= gpGlobals->maxClients && p <= MAXPLAYERS; p++)
	{
		CBasePlayer *pOther = AbPlayer(p);
		if (!pOther || !Alive(pOther) || (pOther->pev->origin - At).Length() > AB_PULSE_RADIUS)
			continue;
		Heal(pOther, 100000);
		Healed++;
		if (pOther != pPlayer)
			MSEventLog_Notice(pOther->edict(), MSLOG_GOOD, UTIL_VarArgs("%s healed you", STRING(pPlayer->pev->netname)));
	}
	ALERT(at_console, "msscript: %s's pulse healed %d player(s)\n", STRING(pPlayer->pev->netname), Healed);
}

//
// What the rest of the plugin asks (the hooks: tsgame.cpp, classplay.cpp, pickups.cpp)
//
// A monster's blow on a player: multiplied by this (the Heavy's barrier)
float MSAbility_DamageTaken(CBasePlayer *pPlayer)
{
	abstate_t *St = pPlayer && ClassOf(pPlayer) >= 0 ? State(pPlayer) : NULL;
	return St && gpGlobals->time < St->BarrierUntil ? AB_BARRIER_TAKEN : 1.0f;
}

// The move speed: multiplied by this (the Recon's burst)
float MSAbility_SpeedScale(CBasePlayer *pPlayer)
{
	abstate_t *St = pPlayer && ClassOf(pPlayer) >= 0 ? State(pPlayer) : NULL;
	return St && gpGlobals->time < St->BurstUntil ? AB_BURST_SPEED : 1.0f;
}
// The most any ability multiplies the move speed by (for the engine's ceiling, classplay.cpp's SpeedCeiling)
float MSAbility_SpeedCeilingScale() { return AB_BURST_SPEED; }

// A player's bullet hits a monster: its damage multiplied by this (the Recon's precise shot, used by the hit)
float MSAbility_HitDamage(CBasePlayer *pPlayer, CBaseEntity *pVictim, int bitsDamageType)
{
	abstate_t *St = pPlayer && ClassOf(pPlayer) >= 0 ? State(pPlayer) : NULL;
	if (!St || !(bitsDamageType & DMG_BULLET))
		return 1.0f;
	float Now = gpGlobals->time;
	if (St->PreciseHitAt > 0 && Now - St->PreciseHitAt < 0.05f && St->PreciseHitAt <= Now)
		return AB_PRECISE_MULT; // a shotgun's other pellets
	if (Now >= St->PreciseUntil)
		return 1.0f;
	St->PreciseUntil = 0;
	St->PreciseHitAt = Now;
	if (pVictim)
	{
		Vector At = pVictim->pev->origin + (pVictim->pev->mins + pVictim->pev->maxs) * 0.5f;
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, At);
		WRITE_BYTE(TE_SPARKS);
		WRITE_COORD(At.x);
		WRITE_COORD(At.y);
		WRITE_COORD(At.z);
		MESSAGE_END();
		Light(At, 12, 255, 230, 120, 3, 60);
		Sound(pVictim->edict(), CHAN_BODY, s_SndPrecise);
	}
	ALERT(at_console, "msscript: %s's precise shot\n", STRING(pPlayer->pev->netname));
	return AB_PRECISE_MULT;
}

// Damage a player's blow or bullet did to a monster: the super's charge
void MSAbility_Dealt(CBasePlayer *pPlayer, float flDealt)
{
	if (pPlayer && flDealt > 0 && ClassOf(pPlayer) >= 0)
		ChargeSuper(pPlayer, flDealt * AB_SUPER_PER_DAMAGE);
}

// A monster a player killed: the super's charge
void MSAbility_OnKill(CBasePlayer *pPlayer)
{
	if (pPlayer && ClassOf(pPlayer) >= 0)
		ChargeSuper(pPlayer, AB_SUPER_PER_KILL);
}

//
// The command: ms_ability grenade|class|super
//
static const char *s_ClassName[MSCLASSES] = {"Barrier", "Burst", "Heal station"};
static const char *s_SuperName[MSCLASSES] = {"Shockwave", "Precise shot", "Pulse"};

static void Say(edict_t *pEdict, const char *pszText) { MSEventLog_Notice(pEdict, MSLOG_NORMAL, pszText); }

// One of the grenades carried is thrown. Take: it leaves the inventory here, else the caller sees to that
#define AB_GRENADE_ITEM "M61 Grenade"
bool MSAbility_ThrowCarried(CBasePlayer *pPlayer, bool Take, msstring &Said)
{
	abstate_t *St = MSHost_Adventure() ? State(pPlayer) : NULL;
	if (!St || !Alive(pPlayer))
	{
		Said = "Not now.";
		return false;
	}
	if (MSGear_Bound(pPlayer))
	{
		Said = "Your hands are not free.";
		return false;
	}
	float Wait = Left(St->Ready[AB_GRENADE]);
	if (Wait > 0)
	{
		Said = UTIL_VarArgs("Grenade is ready in %d s", (int)ceil(Wait));
		return false;
	}
	int idx = pPlayer->entindex();
	if (MSGear_Grenades(pPlayer) < 1 || (Take && MSGear_Ask(UTIL_VarArgs("arp_h9_gear_take %d \"%s\" 1", idx, AB_GRENADE_ITEM)) < 1))
	{
		Said = "You have no grenades.";
		return false;
	}
	if (!Throw(pPlayer))
	{
		if (Take)
			MSGear_Ask(UTIL_VarArgs("arp_h9_gear_give %d \"%s\" 1 1", idx, AB_GRENADE_ITEM));
		Said = "You cannot throw now.";
		return false;
	}
	St->Ready[AB_GRENADE] = gpGlobals->time + AB_GRENADE_COOLDOWN;
	St->NextSend = 0;
	ALERT(at_console, "msscript: %s threw a grenade, %d left\n", STRING(pPlayer->pev->netname), MSGear_Grenades(pPlayer));
	return true;
}

static void UseAbility(CBasePlayer *pPlayer, const char *pszWhich)
{
	edict_t *pEdict = pPlayer->edict();
	int Which = !stricmp(pszWhich, "grenade") ? AB_GRENADE : !stricmp(pszWhich, "class") ? AB_CLASS : !stricmp(pszWhich, "super") ? AB_SUPER : -1;
	if (Which < 0)
	{
		Say(pEdict, "Use ms_ability grenade, ms_ability class or ms_ability super");
		return;
	}
	if (!MSHost_Adventure())
	{
		Say(pEdict, "Abilities work on adventure maps only");
		return;
	}
	// The grenade: one he carries in his weapon slots (TS's grenade weapon) goes first, his inventory's or his class's only when he
	// carries none
	const h9quickthrow_api_t *pQT = QuickThrow();
	if (Which == AB_GRENADE && pQT && Alive(pPlayer) && !MSGear_Bound(pPlayer))
	{
		int Carried = pQT->ThrowCarried(pEdict);
		if (Carried > 0)
			return;
		if (Carried < 0)
		{
			Say(pEdict, "You cannot throw now.");
			return;
		}
	}
	if (Which == AB_GRENADE && pPlayer->m_GearLinked)
	{
		msstring Said;
		if (!MSAbility_ThrowCarried(pPlayer, true, Said))
			Say(pEdict, Said.c_str());
		return;
	}
	int Class = ClassOf(pPlayer);
	abstate_t *St = State(pPlayer);
	if (Class < 0 || !St)
	{
		Say(pEdict, "Choose a character with a class first");
		return;
	}
	if (!Alive(pPlayer))
	{
		Say(pEdict, "You are dead");
		return;
	}
	if (MSGear_Bound(pPlayer))
	{
		Say(pEdict, "Your hands are not free");
		return;
	}
	float Now = gpGlobals->time;
	const char *pszName = STRING(pPlayer->pev->netname);
	if (Which == AB_GRENADE || Which == AB_CLASS)
	{
		float Wait = Left(St->Ready[Which]);
		if (Wait > 0)
		{
			Say(pEdict, UTIL_VarArgs("%s is ready in %d s", Which == AB_GRENADE ? "Grenade" : s_ClassName[Class], (int)ceil(Wait)));
			return;
		}
	}
	if (Which == AB_GRENADE)
	{
		if (!Throw(pPlayer))
		{
			Say(pEdict, "You cannot throw now.");
			return;
		}
		St->Ready[AB_GRENADE] = Now + AB_GRENADE_COOLDOWN;
		ALERT(at_console, "msscript: %s threw a grenade\n", pszName);
	}
	else if (Which == AB_CLASS)
	{
		if (Class == MSCLASS_HEAVY)
		{
			St->BarrierUntil = Now + AB_BARRIER_TIME;
			Sound(pEdict, CHAN_ITEM, s_SndBarrierOn);
		}
		else if (Class == MSCLASS_RECON)
		{
			St->BurstUntil = Now + AB_BURST_TIME;
			UTIL_MakeVectors(Vector(0, pPlayer->pev->v_angle.y, 0));
			pPlayer->pev->velocity = pPlayer->pev->velocity + gpGlobals->v_forward * AB_BURST_DASH;
			int Marked = 0;
			for (int i = gpGlobals->maxClients + 1; i < MSHOST_MAX_ENTS && i < gpGlobals->maxEntities; i++)
			{
				CBaseEntity *pEnt = MSHost_Entity(i);
				if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || !pEnt->IsAlive() || INDEXENT(i)->free || FBitSet(pEnt->pev->effects, EF_NODRAW))
					continue;
				if ((pEnt->pev->origin - pPlayer->pev->origin).Length() > AB_MARK_RADIUS)
					continue;
				Mark(pEnt, Now + AB_MARK_TIME);
				Marked++;
			}
			Sound(pEdict, CHAN_ITEM, s_SndScan);
			if (Marked)
				Say(pEdict, UTIL_VarArgs("%d marked", Marked));
		}
		else if (Class == MSCLASS_ENGINEER)
			Deploy(pPlayer);
		St->Ready[AB_CLASS] = Now + s_ClassCooldown[Class];
		ALERT(at_console, "msscript: %s used %s\n", pszName, s_ClassName[Class]);
	}
	else
	{
		if (St->Charge < AB_SUPER_FULL)
		{
			Say(pEdict, UTIL_VarArgs("%s is charged %d%%", s_SuperName[Class], (int)(St->Charge * 100 / AB_SUPER_FULL)));
			return;
		}
		St->Charge = 0;
		if (Class == MSCLASS_HEAVY)
			Shockwave(pPlayer);
		else if (Class == MSCLASS_RECON)
		{
			St->PreciseUntil = Now + AB_PRECISE_TIME;
			St->PreciseHitAt = 0;
			Sound(pEdict, CHAN_ITEM, s_SndArm);
			Say(pEdict, "Precise shot ready. Make it count");
		}
		else if (Class == MSCLASS_ENGINEER)
			Pulse(pPlayer);
		ALERT(at_console, "msscript: %s used %s\n", pszName, s_SuperName[Class]);
	}
	St->NextSend = 0; // the HUD at once
}

bool MSAbility_Command(edict_t *pEdict)
{
	if (stricmp(CMD_ARGV(0), "ms_ability"))
		return false;
	if (!MSHost_Adventure() && CMD_ARGC() >= 2 && !stricmp(CMD_ARGV(1), "grenade"))
		return false; // TS and match maps: the game throws the grenade he carries (reTS h9_quickthrow.cpp)
	CBasePlayer *pPlayer = AbPlayer(ENTINDEX(pEdict));
	if (pPlayer)
		UseAbility(pPlayer, CMD_ARGC() >= 2 ? CMD_ARGV(1) : "");
	return true;
}

//
// The HUD
//
static int HudProtocol(edict_t *pEdict)
{
	if (s_MsgAbil <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return 0;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msabil") : "";
	return psz ? atoi(psz) : 0;
}

static int Tenths(float Seconds) { return (int)min(30000.0f, max(0.0f, Seconds * 10 + 0.5f)); }

static void Hud(CBasePlayer *pPlayer, abstate_t &St)
{
	edict_t *pEdict = pPlayer->edict();
	int Protocol = HudProtocol(pEdict);
	if (Protocol < AB_PROTOCOL)
		return;
	int Class = St.Class;
	bool Counted = pPlayer->m_GearLinked;
	int Carried = Counted ? min(100, MSGear_Grenades(pPlayer)) : 0;
	if (Class < 0 && (Protocol < AB_PROTOCOL_CARRIED || (Carried < 1 && Left(St.Ready[AB_GRENADE]) <= 0)))
	{
		if (St.Shown)
		{
			MESSAGE_BEGIN(MSG_ONE, s_MsgAbil, NULL, pEdict);
			WRITE_BYTE(AB_MSG_HIDE);
			MESSAGE_END();
			St.Shown = false;
		}
		return;
	}
	bool Living = Alive(pPlayer);
	float Now = gpGlobals->time;
	int Flags[AB_METERS], LeftT[AB_METERS], Total[AB_METERS], Charge[AB_METERS], Active[AB_METERS];
	for (int m = 0; m < AB_METERS; m++)
	{
		if (Class < 0 && m != AB_GRENADE)
		{
			Flags[m] = LeftT[m] = Total[m] = Charge[m] = Active[m] = 0;
			continue;
		}
		float Cooldown = m == AB_GRENADE ? AB_GRENADE_COOLDOWN : m == AB_CLASS ? s_ClassCooldown[Class] : 0;
		float Wait = m < AB_SUPER ? Left(St.Ready[m]) : 0;
		float Running = 0;
		if (m == AB_CLASS)
			Running = Class == MSCLASS_HEAVY ? Left(St.BarrierUntil) : Class == MSCLASS_RECON ? Left(St.BurstUntil) : 0;
		if (m == AB_CLASS && Class == MSCLASS_ENGINEER)
			for (int i = 0; i < AB_STATIONS; i++)
				if (s_Stations[i].pEdict && s_Stations[i].Owner == pPlayer->entindex() && !StationGone(s_Stations[i]))
					Running = max(Running, Left(s_Stations[i].Until));
		if (m == AB_SUPER && Class == MSCLASS_RECON)
			Running = Left(St.PreciseUntil);
		int Pct = m == AB_SUPER ? (int)(St.Charge * 100 / AB_SUPER_FULL) : 0;
		bool Ready = m == AB_SUPER ? St.Charge >= AB_SUPER_FULL : Wait <= 0 && (m != AB_GRENADE || !Counted || Carried > 0);
		Flags[m] = (Ready ? AB_FLAG_READY : 0) | (Running > 0 ? AB_FLAG_ACTIVE : 0) | (Living ? 0 : AB_FLAG_BLOCKED);
		LeftT[m] = Tenths(Wait);
		Total[m] = Tenths(Cooldown);
		Charge[m] = Pct;
		if (m == AB_GRENADE && Counted)
			Flags[m] |= AB_FLAG_COUNTED, Charge[m] = Carried;
		Active[m] = Tenths(Running);
	}
	// what changes the picture beyond the client's own clock: the flags, the charge, a cooldown or effect begun
	int Sig = Class;
	for (int m = 0; m < AB_METERS; m++)
		Sig = Sig * 31 + Flags[m] * 7 + Charge[m] * 1009 + (int)(St.Ready[m < AB_SUPER ? m : 0] * 10) * (m < AB_SUPER ? 1 : 0);
	Sig = Sig * 31 + (int)(St.BarrierUntil * 10) + (int)(St.BurstUntil * 10) * 3 + (int)(St.PreciseUntil * 10) * 5;
	if (St.Shown && Sig == St.SentSig && Now < St.NextSend)
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgAbil, NULL, pEdict);
	WRITE_BYTE(AB_MSG_SHOW);
	WRITE_BYTE(Class < 0 ? AB_NO_CLASS : Class);
	for (int m = 0; m < AB_METERS; m++)
	{
		WRITE_BYTE(Flags[m]);
		WRITE_SHORT(LeftT[m]);
		WRITE_SHORT(Total[m]);
		WRITE_BYTE(Charge[m]);
		WRITE_SHORT(Active[m]);
	}
	MESSAGE_END();
	St.Shown = true;
	St.SentSig = Sig;
	St.NextSend = Now + AB_RESEND;
}

//
// The plugin's calls (plugin.cpp)
//
// The worldspawn, while the engine takes registrations and precaches (after the map's mode is decided)
void MSAbility_MapStart()
{
	s_MsgAbil = REG_USER_MSG("MSAbil", -1);
	s_MsgShake = s_MsgFrags = 0;
	memset(s_St, 0, sizeof(s_St));
	memset(s_Grenades, 0, sizeof(s_Grenades));
	memset(s_Marks, 0, sizeof(s_Marks));
	memset(s_Stations, 0, sizeof(s_Stations));
	s_Precached = false;
	s_SprRing = 0;
	QuickThrow(); // the game's quick throw, and our hooks for its grenade, before any grenade goes off
	if (!MSHost_Adventure())
		return;
	// TS precaches most of these itself (TSPrecache): asked again, they cost nothing
	PRECACHE_MODEL((char *)s_ModelGrenade);
	PRECACHE_MODEL((char *)s_ModelStation);
	s_SprRing = PRECACHE_MODEL((char *)s_SprRingName);
	const char *Sounds[] = {s_SndThrow, s_SndBounce[0], s_SndBounce[1], s_SndBounce[2], s_SndBounce[3], s_SndBarrierOn, s_SndBarrierOff, s_SndScan, s_SndHeal, s_SndShock, s_SndArm, s_SndPrecise};
	for (int i = 0; i < (int)(sizeof(Sounds) / sizeof(Sounds[0])); i++)
		PRECACHE_SOUND((char *)Sounds[i]);
	s_Precached = true;
}

// Every frame
void MSAbility_Think()
{
	if (!MSHost_Adventure())
		return;
	GrenadesThink();
	StationsThink();
	MarksThink(false);
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = AbPlayer(idx);
		if (!pPlayer)
		{
			memset(&s_St[idx], 0, sizeof(abstate_t));
			continue;
		}
		if (FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
			continue;
		abstate_t *St = State(pPlayer);
		if (!St)
			continue;
		entvars_t *pev = pPlayer->pev;
		if (!Alive(pPlayer))
		{
			// a death ends what was running on the player (a station stands on)
			St->BarrierUntil = St->BurstUntil = St->PreciseUntil = 0;
		}
		// the barrier's shell, on while it holds
		bool Want = gpGlobals->time < St->BarrierUntil;
		if (Want && !St->Shelled)
		{
			St->SavedFx = pev->renderfx;
			St->SavedAmt = (int)pev->renderamt;
			St->SavedColor = pev->rendercolor;
			ShellOn(pev, 80, 160, 255, 12);
			St->Shelled = true;
		}
		else if (!Want && St->Shelled)
		{
			if (pev->renderfx == kRenderFxGlowShell)
			{
				pev->renderfx = St->SavedFx;
				pev->renderamt = St->SavedAmt;
				pev->rendercolor = St->SavedColor;
			}
			St->Shelled = false;
			if (Alive(pPlayer))
				Sound(pPlayer->edict(), CHAN_ITEM, s_SndBarrierOff, 0.7f);
		}
		Hud(pPlayer, *St);
	}
}

// The map's end: every shell given back (the edicts go with the map)
void MSAbility_MapEnd()
{
	MarksThink(true);
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		abstate_t &St = s_St[idx];
		edict_t *pEdict = INDEXENT(idx);
		if (St.Shelled && pEdict && !pEdict->free && pEdict->v.renderfx == kRenderFxGlowShell)
		{
			pEdict->v.renderfx = St.SavedFx;
			pEdict->v.renderamt = St.SavedAmt;
			pEdict->v.rendercolor = St.SavedColor;
		}
	}
	memset(s_St, 0, sizeof(s_St));
}

void MSAbility_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	for (int i = 0; i < AB_STATIONS; i++)
		if (s_Stations[i].pEdict && s_Stations[i].Owner == idx)
		{
			if (!StationGone(s_Stations[i]))
				s_Stations[i].pEdict->v.flags |= FL_KILLME;
			s_Stations[i].pEdict = NULL;
		}
	memset(&s_St[idx], 0, sizeof(abstate_t));
}

// msscript_ability <player index|all> charge <percent>|ready|use <grenade|class|super>: for tests, a super charged, the cooldowns ended, an
// ability used as the player's key does
static void Cmd_Ability()
{
	if (CMD_ARGC() < 3)
	{
		SERVER_PRINT("usage: msscript_ability <player index|all> charge <percent>|ready|use <grenade|class|super>\n");
		return;
	}
	// a throw runs other commands, after which the arguments are theirs
	bool All = !stricmp(CMD_ARGV(1), "all");
	int One = atoi(CMD_ARGV(1));
	msstring What = CMD_ARGV(2), Arg = CMD_ARGC() >= 4 ? CMD_ARGV(3) : "";
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAXPLAYERS; i++)
	{
		if (!All && One != i)
			continue;
		CBasePlayer *pPlayer = AbPlayer(i);
		abstate_t *St = pPlayer ? State(pPlayer) : NULL;
		if (!St || (St->Class < 0 && !pPlayer->m_GearLinked))
			continue;
		if (!stricmp(What.c_str(), "charge"))
			St->Charge = AB_SUPER_FULL * max(0.0f, min(1.0f, (float)atof(Arg.len() ? Arg.c_str() : "100") / 100.0f));
		else if (!stricmp(What.c_str(), "use"))
			UseAbility(pPlayer, Arg.c_str());
		else if (!stricmp(What.c_str(), "ready"))
			St->Ready[AB_GRENADE] = St->Ready[AB_CLASS] = 0, St->Charge = AB_SUPER_FULL;
		St->NextSend = 0;
		SERVER_PRINT(UTIL_VarArgs("msscript: %s's super %.0f%%, grenade in %.0f s, class ability in %.0f s\n", STRING(pPlayer->pev->netname),
			St->Charge * 100 / AB_SUPER_FULL, Left(St->Ready[AB_GRENADE]), Left(St->Ready[AB_CLASS])));
	}
}

// Once, as the plugin attaches
void MSAbility_Register()
{
	REG_SVR_COMMAND("msscript_ability", Cmd_Ability);
}
