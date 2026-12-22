/***
*  ts_mechrocket.cpp -- the rocket of the Mech rocket launcher (weapon 41, TSW_MECHROCKET).
*
*  CTSGun::MechRocketShot (ts_gun.cpp) calls TSMechRocketLaunch once per rocket: a trigger pull launches a salvo
*  (h9_mechrocket_salvo rockets, h9_mechrocket_stagger seconds apart). The rocket flies straight at
*  h9_mechrocket_speed with a smoke trail behind it (TE_BEAMFOLLOW) and goes off on the first thing it
*  touches, or when its flight time is up: TSExplosion's blast (h9_mechrocket_damage at the middle, nothing
*  past h9_mechrocket_radius), with the explosion sprite where it lands, and a push (h9_mechrocket_push along
*  the ground, h9_mechrocket_lift up) for the players the blast leaves alive. Every rocket of a salvo is a
*  rocket entity and a blast of its own.
*
*  The weapon's art is not part of reTS. Each file is looked up on disk before it is precached (a precache of
*  a file that is not there stops the map), and what is missing is replaced by stock assets.
***/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h"
#include "weapons.h"
#include "player.h"
#include "ts_weapons.h"
#include "ts_utils.h"  // TSExplosion
#include "gamerules.h" // g_pGameRules: who the blast may hurt
#include "game.h"      // the h9_mechrocket cvars
#include "ts_mechrocket.h"
#include "h9_gore.h"    // H9Gore_Burst
#include "h9_vehicle.h" // the anti-air lock (H9VehSeek)

#include <string.h>
#include <math.h>

extern int gmsgTSServerSetting; // "SrvSett" (TS_gamerulesclass.cpp): a BYTE id and a SHORT value

static const char *const kViewModel = "models/h9/v_mechrocket.mdl";
static const char *const kPlayerModel = "models/h9/p_mechrocket.mdl";
static const char *const kWorldModel = "models/h9/w_mechrocket.mdl";
static const char *const kRocketModel = "models/h9/mechrocket.mdl"; // optional: the rocket in flight
static const char *const kRocketModelStock = "models/rpgrocket.mdl";
static const char *const kRocketModelLast = "models/shrapnel.mdl"; // the weapon precache list has it already
static const char *const kFlashSprite = "sprites/h9_rocket_flash.spr";
static const char *const kSmokeSprite = "sprites/h9_rocket_smoke.spr";
static const char *const kSmokeSpriteStock = "sprites/steam1.spr";
static const char *const kBoomSprite = "sprites/h9_rocket_boom.spr";
static const char *const kBoomSpriteStock = "sprites/zerogxplode.spr";
static const char *const kLaunchSoundFile = "sound/weapons/rocketfire1.wav";
static const char *const kLaunchSound = "weapons/rocketfire1.wav";

static int s_iSmokeSprite = 0;                      // the trail's model index
static int s_iBoomSprite = 0;                       // the explosion sprite's model index
static const char *s_pszRocketModel = kRocketModelLast; // the rocket's model
static bool s_bLaunchSound = false;                 // the launch sound is on disk and precached

// What is on disk, looked up once for each map (the files are read to find out, and the precache lists that
// call TSMechRocketResolveAssets run again for every player's gun).
static bool s_bChecked = false;
static char s_szCheckedMap[64] = "";
static bool s_bModelsOnDisk = false;
static bool s_bFlashOnDisk = false;
static bool s_bSmokeOnDisk = false;
static bool s_bBoomOnDisk = false;
static bool s_bRocketModelOnDisk = false;
static bool s_bRocketModelStockOnDisk = false;
static bool s_bLaunchSoundOnDisk = false;

// True when the engine finds the file (a loose file in the game folder or in a fallback folder).
static bool FileOnDisk(const char *pszName)
{
	int length = 0;
	byte *pFile = LOAD_FILE_FOR_ME((char *)pszName, &length);
	if (!pFile)
		return false;
	FREE_FILE(pFile);
	return true;
}

void TSMechRocketResolveAssets()
{
	if (!s_bChecked || strcmp(s_szCheckedMap, STRING(gpGlobals->mapname)) != 0)
	{
		s_bChecked = true;
		strncpy(s_szCheckedMap, STRING(gpGlobals->mapname), sizeof(s_szCheckedMap) - 1);
		s_szCheckedMap[sizeof(s_szCheckedMap) - 1] = '\0';
		s_bModelsOnDisk = FileOnDisk(kViewModel) && FileOnDisk(kPlayerModel) && FileOnDisk(kWorldModel);
		s_bFlashOnDisk = FileOnDisk(kFlashSprite);
		s_bSmokeOnDisk = FileOnDisk(kSmokeSprite);
		s_bBoomOnDisk = FileOnDisk(kBoomSprite);
		s_bRocketModelOnDisk = FileOnDisk(kRocketModel);
		s_bRocketModelStockOnDisk = FileOnDisk(kRocketModelStock);
		s_bLaunchSoundOnDisk = FileOnDisk(kLaunchSoundFile);
	}

	// The weapon's three models come together or not at all: without them the row wears the M4A1's models,
	// whose animations it uses.
	s_weapon_info *wi = (s_weapon_info *)get_weapon_info(TSW_MECHROCKET);
	const s_weapon_info *base = get_weapon_info(TSW_M4);
	if (s_bModelsOnDisk)
	{
		wi->pszViewModel = kViewModel;
		wi->pszPlayerModel = kPlayerModel;
		wi->pszWorldModel = kWorldModel;
	}
	else
	{
		wi->pszViewModel = base->pszViewModel;
		wi->pszPlayerModel = base->pszPlayerModel;
		wi->pszWorldModel = base->pszWorldModel;
	}

	// The muzzle flash is a temporary sprite the client finds by name (cl_dll/ev_ts.cpp), which needs the
	// server's precache; without the file the client draws the ordinary muzzle sprite.
	if (s_bFlashOnDisk)
		PRECACHE_MODEL((char *)kFlashSprite);

	s_iSmokeSprite = PRECACHE_MODEL((char *)(s_bSmokeOnDisk ? kSmokeSprite : kSmokeSpriteStock));
	s_iBoomSprite = PRECACHE_MODEL((char *)(s_bBoomOnDisk ? kBoomSprite : kBoomSpriteStock));

	if (s_bRocketModelOnDisk)
		s_pszRocketModel = kRocketModel;
	else if (s_bRocketModelStockOnDisk)
		s_pszRocketModel = kRocketModelStock;
	else
		s_pszRocketModel = kRocketModelLast;
	PRECACHE_MODEL((char *)s_pszRocketModel);

	s_bLaunchSound = s_bLaunchSoundOnDisk;
	if (s_bLaunchSound)
		PRECACHE_SOUND((char *)kLaunchSound);
}

// A cvar's value as a whole number of thousandths (or of ones), cut to a range no cvar can overflow.
static int MechRocketWhole(float flValue, float flScale)
{
	if (!(flValue > 0.0f))
		flValue = 0.0f;
	else if (flValue > 1000.0f)
		flValue = 1000.0f;
	return (int)(flValue * flScale + 0.5f);
}

// The setting (TS_SETT_MR_*, ts_weapon_info.h) the cvars give for one id, in the range a client can be told.
static int MechRocketCvarSetting(int id)
{
	switch (id)
	{
	case TS_SETT_MR_CLIP:    return TS_ClampMechRocketSetting(id, MechRocketWhole(h9_mechrocket_clip.value, 1.0f));
	case TS_SETT_MR_RATE:    return TS_ClampMechRocketSetting(id, MechRocketWhole(h9_mechrocket_rate.value, 1000.0f));
	case TS_SETT_MR_RELOAD:  return TS_ClampMechRocketSetting(id, MechRocketWhole(h9_mechrocket_reload.value, 1000.0f));
	case TS_SETT_MR_SALVO:   return TS_ClampMechRocketSetting(id, MechRocketWhole(h9_mechrocket_salvo.value, 1.0f));
	case TS_SETT_MR_STAGGER: return TS_ClampMechRocketSetting(id, MechRocketWhole(h9_mechrocket_stagger.value, 1000.0f));
	default: return 0;
	}
}

// The setting last sent to everyone, per id (-1 = none yet).
static int s_iSettingSent[TS_SETT_MR_COUNT] = {-1, -1, -1, -1, -1};

void TSMechRocketSyncCvars()
{
	for (int k = 0; k < TS_SETT_MR_COUNT; k++)
	{
		const int id = TS_SETT_MR_CLIP + k;
		const int value = MechRocketCvarSetting(id);
		TS_ApplyMechRocketSetting(id, value); // the server's own row, exactly as the clients will have it
		if (value == s_iSettingSent[k])
			continue;
		s_iSettingSent[k] = value;
		if (gmsgTSServerSetting != 0)
		{
			MESSAGE_BEGIN(MSG_ALL, gmsgTSServerSetting);
			WRITE_BYTE(id);
			WRITE_SHORT(value);
			MESSAGE_END();
		}
	}
}

void TSMechRocketTellClient(CBasePlayer *pPlayer)
{
	if (!pPlayer || gmsgTSServerSetting == 0)
		return;
	for (int k = 0; k < TS_SETT_MR_COUNT; k++)
	{
		const int id = TS_SETT_MR_CLIP + k;
		MESSAGE_BEGIN(MSG_ONE, gmsgTSServerSetting, NULL, pPlayer->edict());
		WRITE_BYTE(id);
		WRITE_SHORT(MechRocketCvarSetting(id));
		MESSAGE_END();
	}
}

bool TSMechRocketNoDrop()
{
	return h9_mechrocket_nodrop.value != 0.0f;
}

//============================================================================
// The blast's push. TS gives a living player no knockback from a hit (combat.cpp, CBaseMonster::TakeDamage), so the
// rocket pushes the players it leaves alive itself: away from the middle of the blast and up, by the falloff of its
// damage (full out to the inner radius, nothing at the outer). Whoever the blast may hurt is pushed -- the game rules
// say who that is, friendly fire off spares a teammate -- and the thrower only when h9_mechrocket_selfdamage is 1. A
// player on a ladder or swimming is left alone, a wall between the blast and the player stops the push as it stops
// the shock, and no push leaves a player faster than kMaxPushSpeed.
//============================================================================
static const float kMaxPushSpeed = 1000.0f;

static void MechRocketPush(const Vector &vecBlast, const Vector &vecFlight, entvars_t *pevRocket, entvars_t *pevOwner,
	float flInner, float flOuter)
{
	const float flPush = h9_mechrocket_push.value;
	const float flLift = h9_mechrocket_lift.value;
	if (flPush <= 0.0f && flLift <= 0.0f)
		return;

	CBaseEntity *pAttacker = (pevOwner && pevOwner != pevRocket) ? CBaseEntity::Instance(pevOwner) : NULL;
	const bool bSelf = h9_mechrocket_selfdamage.value != 0.0f;
	const float flSpan = flOuter - flInner;

	CBaseEntity *pEntity = NULL;
	while ((pEntity = UTIL_FindEntityInSphere(pEntity, vecBlast, flOuter)) != NULL)
	{
		if (!pEntity->IsPlayer() || !pEntity->IsAlive() || pEntity->pev->movetype != MOVETYPE_WALK)
			continue;

		const bool bOwner = pAttacker && pEntity == pAttacker;
		if (bOwner && !bSelf)
			continue;
		if (!bOwner && g_pGameRules && !g_pGameRules->FPlayerCanTakeDamage((CBasePlayer *)pEntity, pAttacker))
			continue;

		const Vector vecTarget = pEntity->Center();
		TraceResult tr;
		UTIL_TraceLine(vecBlast, vecTarget, ignore_monsters, ENT(pevRocket), &tr);
		if (tr.flFraction < 1.0f)
			continue;

		const float flDist = (vecTarget - vecBlast).Length();
		float flFall = 1.0f;
		if (flDist > flInner)
			flFall = (flSpan > 0.0f) ? 1.0f - (flDist - flInner) / flSpan : 0.0f;
		if (flFall <= 0.0f)
			continue;

		// away from the middle of the blast along the ground; a player right on it goes the way the rocket flew
		Vector vecAway = vecTarget - vecBlast;
		vecAway.z = 0.0f;
		if (vecAway.Length() < 1.0f)
			vecAway = vecFlight;
		else
			vecAway = vecAway.Normalize();

		Vector vecVelocity = pEntity->pev->velocity + vecAway * (flPush * flFall);
		vecVelocity.z += flLift * flFall;
		const float flSpeed = vecVelocity.Length();
		if (flSpeed > kMaxPushSpeed)
			vecVelocity = vecVelocity * (kMaxPushSpeed / flSpeed);
		pEntity->pev->velocity = vecVelocity;
		if (flLift > 0.0f)
		{
			// a player lifted off the floor is no longer standing on it
			pEntity->pev->flags &= ~FL_ONGROUND;
			pEntity->pev->groundentity = NULL;
		}
	}
}

//============================================================================
// CMechRocket -- the rocket in flight.
//============================================================================
class CMechRocket : public CBaseEntity
{
public:
	void Spawn() override;
	void EXPORT RocketTouch(CBaseEntity *pOther);
	void EXPORT RocketThink();
	int ObjectCaps() override { return CBaseEntity::ObjectCaps() & ~FCAP_ACROSS_TRANSITION; }

	static CMechRocket *Create(entvars_t *pevOwner, const Vector &vecOrigin, const Vector &vecDir);
	void SeekAfter(CBaseEntity *pTarget)
	{
		m_hSeek = pTarget;
		if (pTarget)
			pev->nextthink = gpGlobals->time + 0.03f;
	}

private:
	void Detonate();

	bool m_bDetonated = false;
	float m_flDie = 0.0f; // the time it goes off in the air
	EHANDLE m_hSeek;      // Strategy's anti-air lock: the helicopter it is after
	EHANDLE m_hStruck;    // it reached it
	EHANDLE m_hTouched;   // whom it struck, for the gore
};

void CMechRocket::Spawn()
{
	pev->classname = MAKE_STRING("h9_mechrocket");
	pev->movetype = MOVETYPE_FLY;
	pev->solid = SOLID_BBOX;
	pev->gravity = 0.0f;
	pev->takedamage = DAMAGE_NO;
	SET_MODEL(ENT(pev), s_pszRocketModel);
	UTIL_SetSize(pev, g_vecZero, g_vecZero);
	UTIL_SetOrigin(pev, pev->origin);

	SetTouch(&CMechRocket::RocketTouch);
	SetThink(&CMechRocket::RocketThink);
	pev->nextthink = gpGlobals->time + 0.1f;
	m_flDie = gpGlobals->time + 10.0f;
}

CMechRocket *CMechRocket::Create(entvars_t *pevOwner, const Vector &vecOrigin, const Vector &vecDir)
{
	CMechRocket *pRocket = GetClassPtr((CMechRocket *)NULL);
	if (!pRocket)
		return NULL;
	pRocket->pev->origin = vecOrigin;
	pRocket->pev->angles = UTIL_VecToAngles(vecDir);
	pRocket->Spawn();
	pRocket->pev->owner = ENT(pevOwner);

	float flSpeed = h9_mechrocket_speed.value;
	if (flSpeed < 100.0f)
		flSpeed = 100.0f;
	else if (flSpeed > 4000.0f)
		flSpeed = 4000.0f;
	pRocket->pev->velocity = vecDir * flSpeed;

	// the smoke trail: a beam that follows the rocket and fades behind it
	MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
	WRITE_BYTE(TE_BEAMFOLLOW);
	WRITE_SHORT(pRocket->entindex());
	WRITE_SHORT(s_iSmokeSprite);
	WRITE_BYTE(20);  // life, in tenths of a second
	WRITE_BYTE(6);   // width
	WRITE_BYTE(200); // red
	WRITE_BYTE(200); // green
	WRITE_BYTE(200); // blue
	WRITE_BYTE(200); // brightness
	MESSAGE_END();
	return pRocket;
}

void CMechRocket::RocketTouch(CBaseEntity *pOther)
{
	if (m_bDetonated)
		return;
	if (pOther && pOther->edict() == pev->owner)
		return;
	if (pOther && m_hSeek != 0 && pOther == (CBaseEntity *)m_hSeek)
		m_hStruck = pOther;
	m_hTouched = pOther;

	// the sky is not a target: a rocket that reaches it is gone, with no blast
	const float flSpeed = pev->velocity.Length();
	if (flSpeed > 0.0f)
	{
		const Vector vecAhead = pev->origin + pev->velocity * (8.0f / flSpeed);
		if (UTIL_PointContents(vecAhead) == CONTENTS_SKY)
		{
			m_bDetonated = true;
			SetTouch(nullptr);
			SetThink(nullptr);
			UTIL_Remove(this);
			return;
		}
	}
	Detonate();
}

void CMechRocket::RocketThink()
{
	if (m_bDetonated)
		return;
	if (gpGlobals->time >= m_flDie)
	{
		Detonate();
		return;
	}
	if (m_hSeek != 0)
	{
		bool bNear = false;
		CBaseEntity *pTarget = m_hSeek;
		Vector vecVelocity = pev->velocity;
		if (H9VehSeek(m_hSeek, pev->origin, vecVelocity, 0.03f, bNear) && bNear)
		{
			m_hStruck = pTarget;
			Detonate();
			return;
		}
		pev->velocity = vecVelocity;
		pev->angles = UTIL_VecToAngles(vecVelocity);
		pev->nextthink = gpGlobals->time + 0.03f;
		return;
	}
	pev->nextthink = gpGlobals->time + 0.1f;
}

void CMechRocket::Detonate()
{
	m_bDetonated = true;
	SetTouch(nullptr);
	SetThink(nullptr);

	// the way the rocket flew along the ground: where a player right on the blast is pushed
	Vector vecFlight = pev->velocity;
	vecFlight.z = 0.0f;
	vecFlight = (vecFlight.Length() > 1.0f) ? vecFlight.Normalize() : g_vecZero;

	// the blast stands off the surface the rocket hit, so that it is not inside the wall
	Vector vecBlast = pev->origin;
	const float flSpeed = pev->velocity.Length();
	if (flSpeed > 0.0f)
	{
		const Vector vecDir = pev->velocity * (1.0f / flSpeed);
		TraceResult tr;
		UTIL_TraceLine(pev->origin - vecDir * 8.0f, pev->origin + vecDir * 24.0f, ignore_monsters, ENT(pev), &tr);
		if (tr.flFraction < 1.0f)
			vecBlast = tr.vecEndPos + tr.vecPlaneNormal * 8.0f;
	}

	float flRadius = h9_mechrocket_radius.value;
	if (flRadius < 1.0f)
		flRadius = 1.0f;

	// the explosion sprite, with no sound, light or particles of its own: TSExplosion's client effect has them
	int iScale = (int)(flRadius * 0.2f);
	if (iScale < 10)
		iScale = 10;
	else if (iScale > 120)
		iScale = 120;
	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, vecBlast);
	WRITE_BYTE(TE_EXPLOSION);
	WRITE_COORD(vecBlast.x);
	WRITE_COORD(vecBlast.y);
	WRITE_COORD(vecBlast.z);
	WRITE_SHORT(s_iBoomSprite);
	WRITE_BYTE(iScale); // scale, in tenths
	WRITE_BYTE(15);     // frames a second
	WRITE_BYTE(TE_EXPLFLAG_NOSOUND | TE_EXPLFLAG_NODLIGHTS | TE_EXPLFLAG_NOPARTICLES);
	MESSAGE_END();

	// The thrower is spared its own blast unless h9_mechrocket_selfdamage is on: it is out of the damage
	// test for the length of the call.
	entvars_t *pevOwner = (pev->owner && !pev->owner->free) ? VARS(pev->owner) : pev;
	CBaseEntity *pOwner = (pevOwner != pev) ? CBaseEntity::Instance(pevOwner) : NULL;
	const bool bSpare = pOwner && pOwner->IsPlayer() && h9_mechrocket_selfdamage.value == 0.0f;
	const float flOwnerTakeDamage = bSpare ? pOwner->pev->takedamage : 0.0f;
	if (bSpare)
		pOwner->pev->takedamage = DAMAGE_NO;

	// an anti-air lock's rocket that reached its helicopter: that hit whole, and the splash spares it then
	CBaseEntity *pStruck = m_hStruck;
	float flStruck = DAMAGE_NO;
	if (pStruck && pStruck->pev->takedamage != DAMAGE_NO)
	{
		pStruck->TakeDamage(pev, pevOwner, H9VehSeekDamage(), DMG_BLAST | DMG_NEVERGIB);
		flStruck = pStruck->pev->takedamage;
		pStruck->pev->takedamage = DAMAGE_NO;
	}
	else
		pStruck = NULL;

	if (H9VehShellGib())
		H9Gore_Burst(vecBlast, 0.0f, 0.0f, m_hTouched);
	TSExplosion(vecBlast, pev, pevOwner, h9_mechrocket_damage.value, DMG_BLAST | DMG_NEVERGIB, flRadius * 0.25f,
		flRadius);

	if (bSpare)
		pOwner->pev->takedamage = flOwnerTakeDamage;
	if (pStruck && pStruck->pev->takedamage == DAMAGE_NO && pStruck->IsAlive())
		pStruck->pev->takedamage = flStruck;

	// the players the blast leaves alive are pushed (the ones it kills get TS's own death launch)
	MechRocketPush(vecBlast, vecFlight, pev, pevOwner, flRadius * 0.25f, flRadius);

	UTIL_Remove(this);
}

//============================================================================
// A direction within h9_mechrocket_spread degrees of the aim: a random point of a disc around it, across the aim's
// own right and up (gpGlobals->v_right and v_up, which the caller made from the same aim).
//============================================================================
static Vector MechRocketScatter(const Vector &vecAim)
{
	float flSpread = h9_mechrocket_spread.value;
	if (!(flSpread > 0.0f))
		return vecAim;
	if (flSpread > 15.0f)
		flSpread = 15.0f;
	const float flAngle = RANDOM_FLOAT(0.0f, 6.2831853f);
	const float flReach = tanf(flSpread * (3.14159265f / 180.0f)) * sqrtf(RANDOM_FLOAT(0.0f, 1.0f));
	const Vector vecAside = gpGlobals->v_right * (flReach * cosf(flAngle)) + gpGlobals->v_up * (flReach * sinf(flAngle));
	return (vecAim + vecAside).Normalize();
}

//============================================================================
// TSMechRocketLaunch -- called by CTSGun::MechRocketShot for each rocket of a salvo.
//============================================================================
void TSMechRocketLaunch(CBasePlayer *pPlayer, const Vector &vecSrc, const Vector &vecAim, int iPitch, bool bFollow)
{
	// the first rocket of a pull goes along the aim, the others stray from it
	const Vector vecDir = bFollow ? MechRocketScatter(vecAim) : Vector(vecAim);

	// The launcher is on the Mech's LEFT arm, but the gun position handed in is the player's eye,
	// dead centre (CBasePlayer::GetGunPosition is origin + view_ofs and nothing else), so a rocket
	// left from the middle of its chest. h9_mechrocket_side moves the start sideways: negative is
	// the Mech's left, where the arm is. The trace below still starts at the eye, so a rocket fired
	// with the arm inside a wall is still stopped at the wall rather than being put through it.
	const Vector vecMuzzle = vecSrc + gpGlobals->v_right * h9_mechrocket_side.value;

	// the rocket starts 24 units out along its way, or at the wall that is nearer
	Vector vecStart = vecMuzzle + vecDir * 24.0f;
	TraceResult tr;
	UTIL_TraceLine(vecSrc, vecStart, dont_ignore_monsters, ENT(pPlayer->pev), &tr);
	if (tr.flFraction < 1.0f)
		vecStart = tr.vecEndPos - vecDir * 2.0f;

	CMechRocket *pRocket = CMechRocket::Create(pPlayer->pev, vecStart, vecDir);
	if (pRocket)
		pRocket->SeekAfter(H9VehSeekOf(pPlayer));

	if (!s_bLaunchSound)
		return;
	if (!bFollow)
		EMIT_SOUND_DYN(ENT(pPlayer->pev), CHAN_WEAPON, kLaunchSound, VOL_NORM, ATTN_NORM, 0, iPitch);
	else
	{
		// CHAN_AUTO: the sound is 0.43 s long and the rockets 0.12 s apart, so on CHAN_WEAPON each would cut the one before
		// it short; a little off the pitch keeps the layered copies from sounding as one
		int iFollowPitch = iPitch + RANDOM_LONG(-4, 4);
		if (iFollowPitch < 1)
			iFollowPitch = 1;
		EMIT_SOUND_DYN(ENT(pPlayer->pev), CHAN_AUTO, kLaunchSound, 0.85f, ATTN_NORM, 0, iFollowPitch);
	}
}
