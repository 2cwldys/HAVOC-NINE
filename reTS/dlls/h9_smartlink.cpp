// H9: the smart guns' bend, the game library's half (h9_smartlink.h; the rule in h9_smartlink_calc.h). ASCII only.
//
// msscript's Smart Link (an arm implant) locks monsters in a cone round the crosshair while a smart gun is out and hands them over
// through rets_api v12 SetSmartLocks. A shot of that gun which would miss (it lands nowhere, or on something that takes no damage)
// is turned here to the live lock nearest its line (at most H9SMART_MAX_DEG off), aimed at the middle of the lock's box and traced
// again; blocked by anything but the lock it stays the miss it was. The bent shot does the lock's share of the damage (60% unless
// msscript says otherwise) and the pierce goes on from where it landed, as from any hit. A player is never a lock.
//
// The message TSSmart, to the PVS of the muzzle, for each bent shot (the client draws the curved tracer, cl_dll/ts_bullets.cpp):
//	byte  the shooter's entity index
//	byte  flags: 1 = a slow bullet that homes on the target (the client turns its own copy), 0 = a bent instant shot
//	short the target's entity index
//	coord x3 the start (the muzzle line's source)
//	coord x3 where it lands (an instant shot), the target's middle as it was fired (a slow bullet)
//	short x3 the shot's first direction, unit, x 32000
// The shooter's own client bends its prediction by the same rule (cl_dll/ev_ts.cpp) and skips the message.
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "ts_gun.h"
#include "ts_weapon_info.h"
#include "ts_bullet.h" // UTIL_TraceLine_Expanded
#include "h9_smartlink.h"
#include "h9_smartlink_calc.h"
#include "h9_farspot.h" // H9: places past 4096 units

#include <string.h>

struct SmartLocks
{
	int n;
	EHANDLE target[H9SMART_MAX_LOCKS];
	float scale;
};

static SmartLocks s_locks[MAX_PLAYERS + 1];
static int s_message;

void H9Smart_Messages()
{
	s_message = REG_USER_MSG("TSSmart", -1);
}

void H9Smart_Clear(int slot)
{
	if (slot < 1 || slot > MAX_PLAYERS)
		return;
	s_locks[slot].n = 0;
	for (int i = 0; i < H9SMART_MAX_LOCKS; i++)
		s_locks[slot].target[i] = nullptr;
}

void H9Smart_SetLocks(edict_t *player, int n, edict_t *const *targets, float scale)
{
	const int slot = player ? ENTINDEX(player) : 0;
	if (slot < 1 || slot > MAX_PLAYERS)
		return;
	H9Smart_Clear(slot);
	s_locks[slot].scale = scale;
	if (n <= 0 || !targets)
		return;
	int k = 0;
	for (int i = 0; i < n && k < H9SMART_MAX_LOCKS; i++)
	{
		edict_t *e = targets[i];
		if (!e || e->free || e == player)
			continue;
		CBaseEntity *pEnt = CBaseEntity::Instance(e);
		if (!pEnt || pEnt->IsPlayer() || (e->v.flags & FL_CLIENT) != 0) // monsters only
			continue;
		s_locks[slot].target[k++] = pEnt;
	}
	s_locks[slot].n = k;
}

bool H9Smart_TargetMiddle(CBaseEntity *target, Vector &out)
{
	if (!target || target->pev == nullptr || target->IsPlayer() || (target->pev->flags & FL_CLIENT) != 0)
		return false;
	if (target->pev->deadflag != DEAD_NO || target->pev->takedamage == DAMAGE_NO || target->pev->health <= 0)
		return false;
	h9smart::Middle(target->pev->origin, target->pev->mins, target->pev->maxs, out);
	return true;
}

// the shooter's locks, when he is alive and holds a smart gun; the count
static int ShooterLocks(CBasePlayer *shooter, CBaseEntity **ents, float (*middles)[3], bool *alive)
{
	if (!shooter || !shooter->IsAlive())
		return 0;
	const int slot = shooter->entindex();
	if (slot < 1 || slot > MAX_PLAYERS || s_locks[slot].n <= 0)
		return 0;
	CTSGun *gun = GetPlayerTSGun(shooter);
	if (!gun || !TS_IsSmartWeapon((int)gun->m_weaponType))
		return 0;
	int live = 0;
	for (int i = 0; i < s_locks[slot].n; i++)
	{
		ents[i] = s_locks[slot].target[i];
		Vector m;
		alive[i] = H9Smart_TargetMiddle(ents[i], m);
		middles[i][0] = m.x;
		middles[i][1] = m.y;
		middles[i][2] = m.z;
		if (alive[i])
			live++;
	}
	return live ? s_locks[slot].n : 0;
}

static bool WouldMiss(const TraceResult &tr)
{
	return tr.flFraction == 1.0f || tr.pHit == nullptr || tr.pHit->v.takedamage == DAMAGE_NO;
}

static void Tell(CBasePlayer *shooter, int flags, CBaseEntity *target, const Vector &src, const Vector &hit, const Vector &dir)
{
	if (s_message == 0)
		return;
	const Vector d = dir.Normalize();
	MESSAGE_BEGIN(MSG_PVS, s_message, src);
	WRITE_BYTE(shooter->entindex());
	WRITE_BYTE(flags);
	WRITE_SHORT(target->entindex());
	WRITE_COORD(src.x);
	WRITE_COORD(src.y);
	WRITE_COORD(src.z);
	WRITE_COORD(hit.x);
	WRITE_COORD(hit.y);
	WRITE_COORD(hit.z);
	WRITE_SHORT((int)(d.x * 32000.0f));
	WRITE_SHORT((int)(d.y * 32000.0f));
	WRITE_SHORT((int)(d.z * 32000.0f));
	H9FarSpot_Write(src);
	if (h9far4k::Out(src.x) == 0 && h9far4k::Out(src.y) == 0 && h9far4k::Out(src.z) == 0 && h9far4k::Out(hit.x) | h9far4k::Out(hit.y) | h9far4k::Out(hit.z))
		WRITE_CHAR(0), WRITE_CHAR(0), WRITE_CHAR(0);
	H9FarSpot_Write(hit);
	MESSAGE_END();
}

// the lock a straight shot that would miss is bent to, with its new direction and trace; -1 when none
static CBaseEntity *BendTo(CBasePlayer *shooter, const Vector &src, const Vector &dir, float maxTravel, Vector &newDir,
	TraceResult &bent, float *scale)
{
	CBaseEntity *ents[H9SMART_MAX_LOCKS];
	float middles[H9SMART_MAX_LOCKS][3];
	bool alive[H9SMART_MAX_LOCKS];
	const int n = ShooterLocks(shooter, ents, middles, alive);
	if (n <= 0)
		return nullptr;
	const int pick = h9smart::Pick(src, dir, middles, alive, n);
	if (pick < 0)
		return nullptr;
	float aim[3];
	if (!h9smart::Aim(src, middles[pick], aim))
		return nullptr;
	newDir = Vector(aim[0], aim[1], aim[2]);
	const Vector end = src + newDir * maxTravel;
	memset(&bent, 0, sizeof(bent));
	UTIL_TraceLine_Expanded(src, end, dont_ignore_monsters, ENT(shooter->pev), &bent);
	if (bent.flFraction == 1.0f || bent.pHit != ents[pick]->edict()) // the world or something else is in the way: still a miss
		return nullptr;
	*scale = h9smart::Scale(s_locks[shooter->entindex()].scale);
	return ents[pick];
}

bool H9Smart_Bend(CBasePlayer *shooter, const Vector &src, Vector &dir, TraceResult &tr, float &damage, float maxTravel)
{
	if (!WouldMiss(tr))
		return false;
	Vector newDir;
	TraceResult bent;
	float scale = 1.0f;
	CBaseEntity *target = BendTo(shooter, src, dir, maxTravel, newDir, bent, &scale);
	if (!target)
		return false;
	Tell(shooter, 0, target, src, bent.vecEndPos, dir);
	dir = newDir;
	tr = bent;
	damage *= scale;
	return true;
}

CBaseEntity *H9Smart_SlowTarget(CBasePlayer *shooter, const Vector &src, const Vector &dir, float maxTravel, float *scale)
{
	CBaseEntity *ents[H9SMART_MAX_LOCKS];
	float middles[H9SMART_MAX_LOCKS][3];
	bool alive[H9SMART_MAX_LOCKS];
	if (ShooterLocks(shooter, ents, middles, alive) <= 0) // cheap test first: no trace for a gun without locks
		return nullptr;
	TraceResult tr;
	memset(&tr, 0, sizeof(tr));
	const Vector d = dir.Normalize();
	UTIL_TraceLine_Expanded(src, src + d * maxTravel, dont_ignore_monsters, ENT(shooter->pev), &tr);
	if (!WouldMiss(tr))
		return nullptr;
	Vector newDir;
	TraceResult bent;
	CBaseEntity *target = BendTo(shooter, src, d, maxTravel, newDir, bent, scale);
	if (!target)
		return nullptr;
	Vector mid;
	H9Smart_TargetMiddle(target, mid);
	Tell(shooter, 1, target, src, mid, d);
	return target;
}
