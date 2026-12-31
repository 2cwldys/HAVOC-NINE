// msscript: what the heavy mutants (monsters/heavy_mutant*) need that a script cannot do by itself, all behind one script function,
// $h9heavy(<what>, ...). The scripts decide, this measures and moves.
//
// WHO IS THEIR ENEMY: everybody but themselves: the players, every other mutant and every other character of msscript; and they are
// everybody's. One that nothing can hurt is left alone.
//
//   $h9heavy(body, <group>, <choice>, ...)   the model's body groups; "1"
//   $h9heavy(pick, <count>, <radius>)   1 to count: the look that the fewest near it have, by chance among those
//   $h9heavy(danger)        what comes at it: "rocket", "shot" or "aimed" with "_l" or "_r", the side it may go to, else "none".
//                           rocket: something thrown or fired that will pass within DANGER_NEAR in DANGER_TIME. shot: a player's or
//                           bot's round (gunfire.cpp) that went by or hit within the last SHOT_FRESH. aimed: a player who has had it in his
//                           sights for AIMED_TIME. Nothing from behind counts
//   $h9heavy(free, <units>)  "l", "r" or "none": a side with room and floor so far, by chance when both have
//   $h9heavy(dash, l|r, <units>, <seconds>)   it is moved so far to that side, facing as before; walls and ledges stop it (WALK_MOVE)
//   $h9heavy(aim, <target>, <off>)       the gun is laid on the target, so many units beside it
//   $h9heavy(round, <target>, <units/s>, <degrees>, <range>)   one round: the aim follows the target so fast at the most, the round strays so
//                           far; the flash, the streak and the mark are drawn. Who was hit, or "none"
//   $h9heavy(stun, <who>, <seconds>, <again>)   a player on the ground can only crawl so long, and not again for so many seconds; "1" if it took
//   $h9heavy(alert, <radius>, <target>)   its own kind near it hear of the target: their event hm_alerted <target>
//   $h9heavy(moved)                       units it went since the last call (for its steps)
//   $h9heavy(lead, <radius>)              "1" for the first of its script here, "0" when one that leads is near
#include "inc_weapondefs.h"
#include "Script.h"
#include "Global.h"
#include "animation.h"
#include "logfile.h"
#include "h9_uinfo.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "../host/msfx.h"
#include "../host/mshost.h"
#include "Stats/Races.h"

CBaseEntity *MSHost_Entity(int idx);
extern msstring (*g_pfnMSHeavy)(CBaseEntity *pMe, msstringlist &Params);				 // core/script.cpp
extern void (*g_pfnMSShot)(CBaseEntity *pShooter, const Vector &Src, const Vector &End); // monsters/hearing.cpp

extern bool (*g_pfnMSHeavyRelation)(CMSMonster *pMonster, CMSMonster *pOther, int &Relation); // monsters/msmonsterserver.cpp

#define HEAVY_WORD "heavy_mutant"
#define DANGER_FAR 1100.0f
#define DANGER_NEAR 150.0f
#define DANGER_TIME 1.4f
#define SHOT_NEAR 72.0f
#define SHOT_FRESH 0.35f
#define AIMED_TIME 1.3f
#define AIMED_FAR 1600.0f
#define CRAWL 0.2f // of a player's speed while stunned
#define TRAIL "sprites/h9_bullet_trail.spr"
#define FLASH "sprites/h9_minigun_flash.spr"

struct heavy_t
{
	edict_t *pEdict;
	int Serial;
	float Shot, AimedFrom, AimedLast;
	Vector ShotAt, Aim;
	float LastRound;
	bool Leads;
	unsigned char Look[17]; // pick: which, by how many there are to pick from (0: none yet)
	Vector Was;
	float DashFrom, DashTo, DashLong, DashDone, DashYaw;
};
static heavy_t s_Heavies[64];
struct stun_t
{
	float Until, Again, Speed;
};
static stun_t s_Stun[MAXPLAYERS + 1];

static bool Lives(const heavy_t &H) { return H.pEdict && !H.pEdict->free && H.pEdict->serialnumber == H.Serial && H.pEdict->v.deadflag == DEAD_NO && H.pEdict->v.health > 0; }
static heavy_t &Of(edict_t *pEdict)
{
	heavy_t *pFree = &s_Heavies[0];
	for (int i = 0; i < ARRAYSIZE(s_Heavies); i++)
	{
		if (s_Heavies[i].pEdict == pEdict && s_Heavies[i].Serial == pEdict->serialnumber)
			return s_Heavies[i];
		if (!Lives(s_Heavies[i]))
			pFree = &s_Heavies[i];
	}
	*pFree = heavy_t();
	pFree->pEdict = pEdict;
	pFree->Serial = pEdict->serialnumber;
	return *pFree;
}
static Vector Middle(entvars_t *pev) { return (pev->absmin + pev->absmax) * 0.5f; }
static bool InFront(entvars_t *pev, const Vector &At)
{
	Vector To = At - pev->origin;
	To.z = 0;
	UTIL_MakeVectors(Vector(0, pev->angles.y, 0));
	return DotProduct(To.Normalize(), gpGlobals->v_forward) > -0.15f;
}

// Room to that side (1 left, -1 right) and floor under it
static bool Free(entvars_t *pev, int Side, float Far)
{
	UTIL_MakeVectors(Vector(0, pev->angles.y, 0));
	Vector Way = gpGlobals->v_right * (float)-Side, From = pev->origin + Vector(0, 0, 18);
	TraceResult tr;
	TRACE_MONSTER_HULL(ENT(pev), From, From + Way * Far, dont_ignore_monsters, ENT(pev), &tr);
	if (tr.fStartSolid || tr.flFraction < 0.9f)
		return false;
	for (int i = 1; i <= 3; i++)
	{
		Vector At = From + Way * (Far * i / 3);
		UTIL_TraceLine(At, At - Vector(0, 0, 80), ignore_monsters, ENT(pev), &tr);
		if (tr.flFraction >= 1.0f)
			return false;
		int In = UTIL_PointContents(tr.vecEndPos + Vector(0, 0, 4));
		if (In == CONTENTS_LAVA || In == CONTENTS_SLIME || In == CONTENTS_WATER)
			return false;
	}
	return true;
}
static int Side(entvars_t *pev, float Far, int Want)
{
	if (!Want)
		Want = RANDOM_LONG(0, 1) ? 1 : -1;
	return Free(pev, Want, Far) ? Want : Free(pev, -Want, Far) ? -Want : 0;
}

static msstring Danger(entvars_t *pev, heavy_t &H)
{
	const char *pszWhat = NULL;
	int Want = 0;
	Vector Me = Middle(pev);
	UTIL_MakeVectors(Vector(0, pev->angles.y, 0));
	Vector Left = gpGlobals->v_right * -1.0f;
	for (edict_t *p = g_engfuncs.pfnFindEntityInSphere(NULL, Me, DANGER_FAR); p && ENTINDEX(p) > 0 && !pszWhat; p = g_engfuncs.pfnFindEntityInSphere(p, Me, DANGER_FAR))
	{
		if (p->free || p == ENT(pev) || p->v.owner == ENT(pev) || FBitSet(p->v.flags, FL_CLIENT | FL_MONSTER) || p->v.solid == SOLID_NOT || p->v.solid == SOLID_BSP)
			continue;
		if (p->v.movetype != MOVETYPE_FLY && p->v.movetype != MOVETYPE_FLYMISSILE && p->v.movetype != MOVETYPE_TOSS && p->v.movetype != MOVETYPE_BOUNCE && p->v.movetype != MOVETYPE_BOUNCEMISSILE)
			continue;
		if (p->v.owner && !p->v.owner->free && FBitSet(p->v.owner->v.flags, FL_MONSTER) && MSHost_Entity(ENTINDEX(p->v.owner)) && ((CMSMonster *)MSHost_Entity(ENTINDEX(p->v.owner)))->IsMSMonster() && strstr(((CMSMonster *)MSHost_Entity(ENTINDEX(p->v.owner)))->m_ScriptName.c_str(), HEAVY_WORD))
			continue; // his own kind's
		float Speed = p->v.velocity.Length();
		if (Speed < 220)
			continue;
		Vector To = Me - p->v.origin, Way = p->v.velocity * (1 / Speed);
		float Along = DotProduct(To, Way);
		if (Along <= 0 || Along > Speed * DANGER_TIME)
			continue;
		Vector Miss = To - Way * Along; // from its path to him
		if (Miss.Length() > DANGER_NEAR || !InFront(pev, p->v.origin))
			continue;
		pszWhat = "rocket";
		float Off = DotProduct(Miss, Left);
		Want = Off > 12 ? 1 : Off < -12 ? -1 : 0;
	}
	if (!pszWhat && H.Shot > 0 && gpGlobals->time - H.Shot < SHOT_FRESH && gpGlobals->time >= H.Shot && InFront(pev, H.ShotAt))
		pszWhat = "shot";
	if (!pszWhat)
	{
		bool Aimed = false;
		for (int i = 1; i <= gpGlobals->maxClients && !Aimed; i++)
		{
			edict_t *p = INDEXENT(i);
			if (!p || p->free || !p->pvPrivateData || !FBitSet(p->v.flags, FL_CLIENT) || p->v.deadflag != DEAD_NO || p->v.health <= 0)
				continue;
			Vector Eyes = p->v.origin + p->v.view_ofs, To = Me - Eyes;
			float Far = To.Length();
			if (Far > AIMED_FAR || Far < 1 || !InFront(pev, p->v.origin))
				continue;
			UTIL_MakeVectors(p->v.v_angle);
			if (DotProduct(To * (1 / Far), gpGlobals->v_forward) < 0.9f || (To - gpGlobals->v_forward * DotProduct(To, gpGlobals->v_forward)).Length() > 40)
				continue;
			TraceResult tr;
			UTIL_TraceLine(Eyes, Me, ignore_monsters, p, &tr);
			Aimed = tr.flFraction >= 1.0f;
		}
		if (!Aimed || gpGlobals->time - H.AimedLast > 0.6f || gpGlobals->time < H.AimedLast)
			H.AimedFrom = gpGlobals->time;
		H.AimedLast = gpGlobals->time;
		if (Aimed && gpGlobals->time - H.AimedFrom > AIMED_TIME)
			pszWhat = "aimed";
	}
	if (!pszWhat)
		return "none";
	int Go = Side(pev, pszWhat[0] == 'r' ? 200.0f : 150.0f, Want);
	if (!Go)
		return "none";
	msstring Out = pszWhat;
	Out += Go > 0 ? "_l" : "_r";
	return Out;
}

static bool Heavy(CMSMonster *pWho) { return !pWho->IsPlayer() && !strncmp(pWho->m_ScriptName.c_str(), "monsters/heavy_mutant", 21); }
static bool Relation(CMSMonster *pMonster, CMSMonster *pOther, int &Out)
{
	bool Me = Heavy(pMonster), Him = Heavy(pOther);
	if (!Me && !Him)
		return false;
	Out = Me && Him ? RELATIONSHIP_AL : (Me ? pOther : pMonster)->pev->takedamage == DAMAGE_NO ? RELATIONSHIP_NO : RELATIONSHIP_HT;
	return true;
}

static void Shot(CBaseEntity *pShooter, const Vector &Src, const Vector &End)
{
	Vector Way = End - Src;
	float Long = Way.Length();
	if (Long < 1)
		return;
	Way = Way * (1 / Long);
	for (int i = 0; i < ARRAYSIZE(s_Heavies); i++)
	{
		heavy_t &H = s_Heavies[i];
		if (!Lives(H))
			continue;
		Vector To = Middle(&H.pEdict->v) - Src;
		float Along = max(0.0f, min(Long, DotProduct(To, Way)));
		if ((To - Way * Along).Length() > SHOT_NEAR + (H.pEdict->v.size.x * 0.5f))
			continue;
		H.Shot = gpGlobals->time;
		H.ShotAt = Src;
	}
}

static void Coords(const Vector &v)
{
	WRITE_COORD(v.x);
	WRITE_COORD(v.y);
	WRITE_COORD(v.z);
}

static msstring Round(entvars_t *pev, heavy_t &H, CBaseEntity *pTarget, float Follow, float Stray, float Range)
{
	Vector Want = pTarget ? Middle(pTarget->pev) + Vector(0, 0, 4) : H.Aim, Go = Want - H.Aim;
	float Step = Follow * max(0.02f, min(0.25f, gpGlobals->time - H.LastRound)), Far = Go.Length();
	H.LastRound = gpGlobals->time;
	H.Aim = Far <= Step ? Want : H.Aim + Go * (Step / Far);
	Vector Mouth, Turn;
	GET_ATTACHMENT(ENT(pev), 0, Mouth, Turn);
	Vector From = Vector(pev->origin.x, pev->origin.y, Mouth.z); // from over his feet: a man right before the barrels is hit too
	Vector Way = (H.Aim - From).Normalize();
	UTIL_MakeVectors(UTIL_VecToAngles(Way));
	float s = (float)tan(Stray * M_PI / 180.0);
	float a, b;
	do
	{
		a = RANDOM_FLOAT(-1, 1);
		b = RANDOM_FLOAT(-1, 1);
	} while (a * a + b * b > 1);
	Way = (Way + gpGlobals->v_right * (a * s) + gpGlobals->v_up * (b * s)).Normalize();
	TraceResult tr;
	UTIL_TraceLine(From, From + Way * Range, dont_ignore_monsters, ENT(pev), &tr);
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Mouth);
	WRITE_BYTE(TE_TRACER);
	Coords(Mouth);
	Coords(tr.vecEndPos);
	MESSAGE_END();
	int Trail = MSFx_ModelIndex(TRAIL);
	if (Trail > 0 && (tr.vecEndPos - Mouth).Length() > 60)
	{
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Mouth);
		WRITE_BYTE(TE_BEAMPOINTS);
		Coords(Mouth);
		Coords(tr.vecEndPos);
		WRITE_SHORT(Trail);
		WRITE_BYTE(0);
		WRITE_BYTE(0);
		WRITE_BYTE(1); // a tenth of a second
		WRITE_BYTE(6);
		WRITE_BYTE(0);
		WRITE_BYTE(255);
		WRITE_BYTE(170);
		WRITE_BYTE(70);
		WRITE_BYTE(90);
		WRITE_BYTE(0);
		MESSAGE_END();
	}
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Mouth);
	WRITE_BYTE(TE_DLIGHT);
	Coords(Mouth);
	WRITE_BYTE(18);
	WRITE_BYTE(255);
	WRITE_BYTE(190);
	WRITE_BYTE(90);
	WRITE_BYTE(1);
	WRITE_BYTE(60);
	MESSAGE_END();
	int Flash = MSFx_ModelIndex(FLASH);
	if (Flash > 0)
	{
		MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, Mouth);
		WRITE_BYTE(TE_EXPLOSION);
		Coords(Mouth + Way * 6);
		WRITE_SHORT(Flash);
		WRITE_BYTE(RANDOM_LONG(3, 5));
		WRITE_BYTE(40);
		WRITE_BYTE(TE_EXPLFLAG_NODLIGHTS | TE_EXPLFLAG_NOSOUND | TE_EXPLFLAG_NOPARTICLES);
		MESSAGE_END();
	}
	if (tr.flFraction >= 1.0f)
		return "none";
	CBaseEntity *pHit = tr.pHit && ENTINDEX(tr.pHit) > 0 ? MSHost_Entity(ENTINDEX(tr.pHit)) : NULL;
	char szHit[48]; // our own sounds: TE_GUNSHOT whines Half-Life's ricochet each time, ten times a second
	const bool Body = pHit && (pHit->IsPlayer() || pHit->IsMSMonster());
	_snprintf(szHit, sizeof(szHit) - 1, "monsters/minigun_mutant/%s%ld.wav", Body ? "body" : "wall", RANDOM_LONG(1, 4));
	szHit[sizeof(szHit) - 1] = 0;
	if (Body)
	{
		UTIL_EmitAmbientSound(ENT(pHit->pev), tr.vecEndPos, szHit, 0.8f, 1.0f, 0, RANDOM_LONG(93, 107));
		return EntToString(pHit);
	}
	if (UTIL_PointContents(tr.vecEndPos) != CONTENTS_SKY)
	{
		g_engfuncs.pfnParticleEffect(tr.vecEndPos, g_vecZero, 0, 20); // the dust of TE_GUNSHOT
		UTIL_EmitAmbientSound(ENT(0), tr.vecEndPos, szHit, 0.5f, 1.3f, 0, RANDOM_LONG(93, 107));
	}
	return "none";
}

static msstring Stun(CBaseEntity *pWho, float Seconds, float Again)
{
	int idx = pWho ? pWho->entindex() : 0;
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS || !pWho->IsAlive() || !FBitSet(pWho->pev->flags, FL_ONGROUND))
		return "0";
	stun_t &S = s_Stun[idx];
	if (S.Again > gpGlobals->time && S.Again < gpGlobals->time + Again + 1)
		return "0";
	S.Until = gpGlobals->time + Seconds;
	S.Again = gpGlobals->time + Again;
	pWho->pev->velocity.x *= 0.2f;
	pWho->pev->velocity.y *= 0.2f;
	return "1";
}
static bool Stunned(int idx) { return s_Stun[idx].Until > gpGlobals->time && s_Stun[idx].Until < gpGlobals->time + 10; }
// classplay.cpp's KeepSpeed asks on an adventure map, where it gives every player his speed
float MSHeavy_SpeedScale(int idx) { return idx >= 1 && idx <= MAXPLAYERS && Stunned(idx) ? CRAWL : 1.0f; }

static bool MSHeavy_Weak() { return !stricmp(STRING(gpGlobals->mapname), "h9_tsrp_hive"); } // lurkers.cpp, LURK_HIVE

static msstring Call(CBaseEntity *pMe, msstringlist &Params)
{
	if (!pMe || Params.size() < 1)
		return "0";
	entvars_t *pev = pMe->pev;
	heavy_t &H = Of(ENT(pev));
	msstring &What = Params[0];
	int n = (int)Params.size();
#define NUM(i, d) (n > (i) ? (float)atof(Params[i]) : (d))
#define WHO(i) (n > (i) ? pMe->RetrieveEntity(Params[i]) : NULL)
	if (What == "danger")
		return Danger(pev, H);
	if (What == "round")
		return Round(pev, H, WHO(1), NUM(2, 260), NUM(3, 1.5f), NUM(4, 1800));
	if (What == "aim")
	{
		CBaseEntity *pTarget = WHO(1);
		float Off = NUM(2, 40);
		H.Aim = (pTarget ? Middle(pTarget->pev) : pev->origin) + Vector(RANDOM_FLOAT(-Off, Off), RANDOM_FLOAT(-Off, Off), RANDOM_FLOAT(-Off, Off) * 0.3f);
		H.LastRound = gpGlobals->time;
		return "1";
	}
	if (What == "body")
	{
		void *pModel = GET_MODEL_PTR(ENT(pev));
		for (int i = 1; pModel && i + 1 < n; i += 2)
			SetBodygroup(pModel, pev, atoi(Params[i]), atoi(Params[i + 1]));
		return "1";
	}
	if (What == "pick")
	{
		int Of = max(1, min(16, (int)NUM(1, 1))), Used[17] = {0}, Best = 0, nBest = 0;
		for (int i = 0; i < ARRAYSIZE(s_Heavies); i++)
		{
			heavy_t &O = s_Heavies[i];
			if (O.pEdict != ENT(pev) && O.Look[Of] && Lives(O) && (O.pEdict->v.origin - pev->origin).Length() < NUM(2, 1500))
				Used[O.Look[Of]]++;
		}
		for (int i = 1; i <= Of; i++)
		{
			if (Best && Used[i] > Used[Best])
				continue;
			nBest = Best && Used[i] == Used[Best] ? nBest + 1 : 1;
			if (nBest == 1 || !RANDOM_LONG(0, nBest - 1))
				Best = i;
		}
		H.Look[Of] = Best;
		return UTIL_VarArgs("%d", Best);
	}
	if (What == "free")
	{
		int Go = Side(pev, NUM(1, 150), 0);
		return Go > 0 ? "l" : Go < 0 ? "r" : "none";
	}
	if (What == "dash" && n >= 4)
	{
		H.DashFrom = gpGlobals->time;
		H.DashTo = gpGlobals->time + max(0.1f, NUM(3, 0.4f));
		H.DashLong = NUM(2, 150);
		H.DashDone = 0;
		H.DashYaw = pev->angles.y + (Params[1] == "l" ? 90.0f : -90.0f);
		return "1";
	}
	if (What == "moved")
	{
		float Far = (pev->origin - H.Was).Length2D();
		H.Was = pev->origin;
		return UTIL_VarArgs("%.1f", Far > 200 ? 0.0f : Far);
	}
	if (What == "stun")
		return Stun(WHO(1), NUM(2, 1.2f), NUM(3, 8));
	if (What == "weak") // in Hive City every heavy mutant has 100 health and the first of a pack 200 (the owner, 2026-12-31)
		return MSHeavy_Weak() ? "1" : "0";
	if (What == "alert" || What == "lead")
	{
		float Radius = NUM(1, 1200);
		bool Alone = true;
		msstring Mine = ((CMSMonster *)pMe)->m_ScriptName;
		for (int i = 0; i < ARRAYSIZE(s_Heavies); i++)
		{
			heavy_t &O = s_Heavies[i];
			if (O.pEdict == ENT(pev) || !Lives(O) || (O.pEdict->v.origin - pev->origin).Length() > Radius)
				continue;
			CMSMonster *pOther = (CMSMonster *)MSHost_Entity(ENTINDEX(O.pEdict));
			if (!pOther || !pOther->IsMSMonster())
				continue;
			if (What == "lead")
			{
				if (O.Leads && (MSHeavy_Weak() || !strcmp(pOther->m_ScriptName.c_str(), Mine.c_str()) || (strstr(pOther->m_ScriptName.c_str(), "_ripper") && strstr(Mine.c_str(), "_ripper")))) // of any strain
					Alone = false;
				continue;
			}
			msstringlist Tell;
			Tell.add(n > 2 ? Params[2] : msstring("none"));
			pOther->CallScriptEvent("hm_alerted", &Tell);
		}
		if (What == "lead")
			H.Leads = Alone;
		return Alone ? "1" : "0";
	}
#undef NUM
#undef WHO
	return "0";
}

void MSHeavy_Think() // plugin.cpp, every frame
{
	for (int i = 0; i < ARRAYSIZE(s_Heavies); i++)
	{
		heavy_t &H = s_Heavies[i];
		if (H.DashTo <= 0)
			continue;
		if (!Lives(H) || gpGlobals->time < H.DashFrom)
		{
			H.DashTo = 0;
			continue;
		}
		float t = min(1.0f, (gpGlobals->time - H.DashFrom) / (H.DashTo - H.DashFrom)), Want = H.DashLong * 0.5f * (1 - (float)cos(M_PI * t));
		while (Want - H.DashDone > 1)
		{
			float Step = min(12.0f, Want - H.DashDone);
			H.DashDone += Step;
			if (!WALK_MOVE(H.pEdict, H.DashYaw, Step, WALKMOVE_NORMAL))
			{
				H.DashTo = 0;
				break;
			}
		}
		if (t >= 1)
			H.DashTo = 0;
	}
	bool Theirs = MSHost_Adventure(); // KeepSpeed does it there
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		stun_t &S = s_Stun[idx];
		if (S.Until <= 0)
			continue;
		edict_t *p = INDEXENT(idx);
		bool Here = p && !p->free && FBitSet(p->v.flags, FL_CLIENT);
		if (Here && !Theirs && Stunned(idx) && p->v.deadflag == DEAD_NO)
		{
			if (S.Speed <= 0 || (int)(p->v.maxspeed + 0.5f) != (int)(S.Speed * CRAWL + 0.5f)) // his own, or one that was given to him meanwhile
			{
				S.Speed = p->v.maxspeed > 1 ? p->v.maxspeed : 320;
				g_engfuncs.pfnSetClientMaxspeed(p, (float)(int)(S.Speed * CRAWL + 0.5f));
			}
			continue;
		}
		if (Stunned(idx) && Here && p->v.deadflag == DEAD_NO)
			continue;
		if (Here && S.Speed > 0 && (int)(p->v.maxspeed + 0.5f) == (int)(S.Speed * CRAWL + 0.5f))
			g_engfuncs.pfnSetClientMaxspeed(p, S.Speed);
		S.Until = S.Speed = 0;
	}
}

void MSHeavy_MapStart() // plugin.cpp: a new map's clock
{
	memset(s_Stun, 0, sizeof(s_Stun));
	for (int i = 0; i < ARRAYSIZE(s_Heavies); i++)
		s_Heavies[i] = heavy_t();
}

void MSHeavy_Register()
{
	g_pfnMSHeavy = Call;
	g_pfnMSShot = Shot;
	g_pfnMSHeavyRelation = Relation;
}
