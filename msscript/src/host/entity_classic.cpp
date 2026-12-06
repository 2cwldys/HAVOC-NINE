// msscript: Classic's CBaseEntity and EHANDLE members, copied unchanged (GPLv3, as Classic). They act on the
// interpreter's own entities: monsters the plugin makes and its stand-ins for TS players. The ones that reach
// Classic's combat, decals or node graph are in msworld.cpp until the monster stage.
#include "inc_weapondefs.h"
#include "logfile.h"

// From Classic's server/Half-life/cbase.cpp:505
edict_t *EHANDLE::Get(void)
{
	if (m_pent)
	{
		if (m_pent->serialnumber == m_serialnumber)
			return m_pent;
		else
			return NULL;
	}
	return NULL;
};

// From Classic's server/Half-life/cbase.cpp:517
edict_t *EHANDLE::Set(edict_t *pent)
{
	m_pent = pent;
	if (pent)
		m_serialnumber = m_pent->serialnumber;
	return pent;
};

// From Classic's server/Half-life/cbase.cpp:525
EHANDLE ::operator CBaseEntity *()
{
	return (CBaseEntity *)GET_PRIVATE(Get());
};

// From Classic's server/Half-life/cbase.cpp:530
CBaseEntity *EHANDLE ::operator=(CBaseEntity *pEntity)
{
	if (pEntity)
	{
		m_pent = ENT(pEntity->pev);
		if (m_pent)
			m_serialnumber = m_pent->serialnumber;
	}
	else
	{
		m_pent = NULL;
		m_serialnumber = 0;
	}
	return pEntity;
}

// From Classic's server/Half-life/cbase.cpp:546
EHANDLE ::operator int()
{
	return Get() != NULL;
}

// From Classic's server/Half-life/cbase.cpp:551
CBaseEntity *EHANDLE ::operator->()
{
	return (CBaseEntity *)GET_PRIVATE(Get());
}

// From Classic's server/Half-life/cbase.cpp:557
int CBaseEntity ::TakeHealth(float flHealth, int bitsDamageType)
{
	if (!pev->takedamage)
		return 0;

	// heal
	if (pev->health >= pev->max_health)
		return 0;

	pev->health += flHealth;

	if (pev->health > pev->max_health)
		pev->health = pev->max_health;

	return 1;
}

// From Classic's server/Half-life/cbase.cpp:576
int CBaseEntity ::TakeDamage(entvars_t *pevInflictor, entvars_t *pevAttacker, float flDamage, int bitsDamageType)
{
	Vector vecTemp;

	if (!pev->takedamage)
		return 0;

	// UNDONE: some entity types may be immune or resistant to some bitsDamageType

	// if Attacker == Inflictor, the attack was a melee or other instant-hit attack.
	// (that is, no actual entity projectile was involved in the attack so use the shooter's origin).
	if (pevAttacker == pevInflictor)
	{
		vecTemp = pevInflictor->origin - (VecBModelOrigin(pev));
	}
	else
	// an actual missile was involved.
	{
		vecTemp = pevInflictor->origin - (VecBModelOrigin(pev));
	}

	// this global is still used for glass and other non-monster killables, along with decals.
	g_vecAttackDir = vecTemp.Normalize();

	// save damage based on the target's armor level

	// figure momentum add (don't let hurt brushes or other triggers move player)
	if ((!FNullEnt(pevInflictor)) && (pev->movetype == MOVETYPE_WALK || pev->movetype == MOVETYPE_STEP) && (pevAttacker->solid != SOLID_TRIGGER))
	{
		Vector vecDir = pev->origin - (pevInflictor->absmin + pevInflictor->absmax) * 0.5;
		vecDir = vecDir.Normalize();

		float flForce = flDamage * ((32 * 32 * 72.0) / (pev->size.x * pev->size.y * pev->size.z)) * 5;

		if (flForce > 1000.0)
			flForce = 1000.0;
		pev->velocity = pev->velocity + vecDir * flForce;
	}

	// do the damage
	pev->health -= flDamage;
	if (pev->health <= 0)
	{
		Killed(pevAttacker, GIB_NORMAL);
		return 0;
	}

	return 1;
}

// From Classic's server/Half-life/cbase.cpp:626
void CBaseEntity ::Killed(entvars_t *pevAttacker, int iGib)
{
	pev->takedamage = DAMAGE_NO;
	pev->deadflag = DEAD_DEAD;
	UTIL_Remove(this);
}

// From Classic's server/Half-life/cbase.cpp:633
CBaseEntity *CBaseEntity::GetNextTarget(void)
{
	if (FStringNull(pev->target))
		return NULL;
	edict_t *pTarget = FIND_ENTITY_BY_TARGETNAME(NULL, STRING(pev->target));
	if (FNullEnt(pTarget))
		return NULL;

	return Instance(pTarget);
}

// From Classic's server/Half-life/cbase.cpp:686
void SetObjectCollisionBox(entvars_t *pev)
{
	if ((pev->solid == SOLID_BSP) &&
		(pev->angles.x || pev->angles.y || pev->angles.z))
	{ // expand for rotation
		float max, v;
		int i;

		max = 0;
		for (i = 0; i < 3; i++)
		{
			v = fabs(pev->mins[i]);
			if (v > max)
				max = v;
			v = fabs(pev->maxs[i]);
			if (v > max)
				max = v;
		}
		for (i = 0; i < 3; i++)
		{
			pev->absmin[i] = pev->origin[i] - max;
			pev->absmax[i] = pev->origin[i] + max;
		}
	}
	else
	{
		pev->absmin = pev->origin + pev->mins;
		pev->absmax = pev->origin + pev->maxs;
	}

	pev->absmin.x -= 1;
	pev->absmin.y -= 1;
	pev->absmin.z -= 1;
	pev->absmax.x += 1;
	pev->absmax.y += 1;
	pev->absmax.z += 1;
}

// From Classic's server/Half-life/cbase.cpp:724
void CBaseEntity::SetObjectCollisionBox(void)
{
	::SetObjectCollisionBox(pev);
}

// From Classic's server/Half-life/cbase.cpp:762
BOOL CBaseEntity ::IsInWorld(void)
{
	// position
	if (pev->origin.x >= 4096)
		return FALSE;
	if (pev->origin.y >= 4096)
		return FALSE;
	if (pev->origin.z >= 4096)
		return FALSE;
	if (pev->origin.x <= -4096)
		return FALSE;
	if (pev->origin.y <= -4096)
		return FALSE;
	if (pev->origin.z <= -4096)
		return FALSE;
	// speed
	if (pev->velocity.x >= 2000)
		return FALSE;
	if (pev->velocity.y >= 2000)
		return FALSE;
	if (pev->velocity.z >= 2000)
		return FALSE;
	if (pev->velocity.x <= -2000)
		return FALSE;
	if (pev->velocity.y <= -2000)
		return FALSE;
	if (pev->velocity.z <= -2000)
		return FALSE;

	return TRUE;
}

// From Classic's server/Half-life/subs.cpp:118
void CBaseEntity ::SUB_Remove(void)
{
	UpdateOnRemove();
	/*if (pev->health > 0)
	{
		// this situation can screw up monsters who can't tell their entity pointers are invalid.
		pev->health = 0;
		ALERT( at_aiconsole, "SUB_Remove called on entity with health > 0\n");
	}*/

	//Master Sword - Deallocate mod memory the entity used

	Deactivate();
	//edict()->free = true; 	//MIB FEB2010_04 New: attempt to free edicts (fail)
	REMOVE_ENTITY(ENT(pev));
}

// From Classic's server/Half-life/subs.cpp:136
void CBaseEntity ::SUB_DoNothing(void)
{
}

// (Classic's combat.cpp is in src/monsters/ whole: its CBaseEntity functions are there)

// From Classic's server/entity.cpp:19
void CBaseEntity::CounterEffect(CBaseEntity *pInflictor, int iEffect, void *pExtraData)
{
	if (iEffect == CE_HITWORLD)
		return;

	//Let the object know it hit a wall
	pInflictor->CounterEffect(this, CE_HITWORLD, NULL);
}

// From Classic's server/entity.cpp:27
void CBaseEntity::SetFollow(CBaseEntity *pTarget, int Flags)
{
	if (pTarget)
	{
		//Special follow type.  Follows and rotates with the entity while offset by a certain amount
		float Distance = (pev->origin - pTarget->pev->origin).Length();
		Vector RelAngles = UTIL_VecToAngles(pev->origin - pTarget->pev->origin) - pTarget->pev->angles;
		RelAngles.x *= -1;
		UTIL_MakeVectorsPrivate(RelAngles, pev->vuser1, NULL, NULL);
		pev->vuser1 *= Distance;
		pev->angles -= pTarget->pev->angles;
		pev->angles.x *= -1;
		pev->owner = pTarget->edict();
		SetBits(pev->playerclass, ENT_EFFECT_FOLLOW_ROTATE | Flags);
		m_AttachToEnt = pTarget;
	}
	else
	{
		CBaseEntity *pOwner = m_AttachToEnt.Entity();
		if (pOwner && pOwner->IsAlive())
			pev->angles += pOwner->pev->angles; //Update my angles

		pev->vuser1 = g_vecZero;
		pev->owner = NULL;
		ClearBits(pev->playerclass, ENT_EFFECT_FOLLOW_ROTATE);
		m_AttachToEnt = NULL;
	}
}

// From Classic's server/entity.cpp:55
bool CBaseEntity::CanDamage(CBaseEntity *pOther)
{
	return (pOther->pev->takedamage > DAMAGE_NO) &&	   //The entity can take damage
		   (!FBitSet(pOther->pev->flags, FL_GODMODE)); //The entity is not invulnerable;
}

// From Classic's server/entity.cpp:60
void CBaseEntity::SUB_FadeOut(float FadeDuration)
{
	m_FadeDuration = FadeDuration;
	m_TimeFadeStart = gpGlobals->time;
	SetThink(&CBaseEntity::Think_FadeOut);
	pev->nextthink = gpGlobals->time + 0.1f;
}

// From Classic's server/entity.cpp:68
void CBaseEntity ::Think_FadeOut(void)
{
	float Duration = gpGlobals->time - m_TimeFadeStart;
	if (Duration >= m_FadeDuration)
	{
		pev->renderamt = 0;
		SUB_Remove();
		return;
	}

	float FadeRatio = Duration / m_FadeDuration;

	FadeRatio = max(FadeRatio, 0.0f);
	FadeRatio = min(FadeRatio, 1.0f);

	pev->renderamt = 255 * FadeRatio;
	pev->nextthink = gpGlobals->time + 0.1f;
}

// From Classic's server/bmodels.cpp:42
Vector VecBModelOrigin(entvars_t *pevBModel)
{
	return pevBModel->absmin + (pevBModel->size * 0.5);
}
