// msscript: pieces of Classic's Half-Life monster and utility code the monster needs, copied whole by
// tools/extract.mjs (its monsters.cpp is Half-Life's schedule AI, which Master Sword's monsters do not use).
#include "inc_weapondefs.h"
#include "monsters.h"
#include "func_break.h"
#include "soundent.h"
#include "animation.h"
#include "decals.h"
extern DLL_GLOBAL short g_sModelIndexBloodDrop, g_sModelIndexBloodSpray; // host/weapons_classic.cpp

entvars_t *g_pevLastInflictor; // Classic's player.cpp:1330: set in combat.cpp, for death messages

// From Classic's server/Half-life/monsters.cpp:2482
void CBaseMonster ::MakeIdealYaw(Vector vecTarget)
{
	Vector vecProjection;

	// strafing monster needs to face 90 degrees away from its goal
	if (m_movementActivity == ACT_STRAFE_LEFT)
	{
		vecProjection.x = -vecTarget.y;
		vecProjection.y = vecTarget.x;

		pev->ideal_yaw = UTIL_VecToYaw(vecProjection - pev->origin);
	}
	else if (m_movementActivity == ACT_STRAFE_RIGHT)
	{
		vecProjection.x = vecTarget.y;
		vecProjection.y = vecTarget.x;

		pev->ideal_yaw = UTIL_VecToYaw(vecProjection - pev->origin);
	}
	else
	{
		pev->ideal_yaw = UTIL_VecToYaw(vecTarget - pev->origin);
	}
}

// From Classic's server/Half-life/monsters.cpp:2984
BOOL CBaseMonster ::FCheckAITrigger(void)
{
	BOOL fFireTarget;

	if (m_iTriggerCondition == AITRIGGER_NONE)
	{
		// no conditions, so this trigger is never fired.
		return FALSE;
	}

	fFireTarget = FALSE;

	switch (m_iTriggerCondition)
	{
	case AITRIGGER_SEEPLAYER_ANGRY_AT_PLAYER:
		if (m_hEnemy != NULL && m_hEnemy->IsPlayer() && HasConditions(bits_COND_SEE_ENEMY))
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_SEEPLAYER_UNCONDITIONAL:
		if (HasConditions(bits_COND_SEE_CLIENT))
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_SEEPLAYER_NOT_IN_COMBAT:
		if (HasConditions(bits_COND_SEE_CLIENT) &&
			m_MonsterState != MONSTERSTATE_COMBAT &&
			m_MonsterState != MONSTERSTATE_PRONE &&
			m_MonsterState != MONSTERSTATE_SCRIPT)
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_TAKEDAMAGE:
		if (m_afConditions & (bits_COND_LIGHT_DAMAGE | bits_COND_HEAVY_DAMAGE))
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_DEATH:
		if (pev->deadflag != DEAD_NO)
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_HALFHEALTH:
		if (IsAlive() && pev->health <= (pev->max_health / 2))
		{
			fFireTarget = TRUE;
		}
		break;
		/*

  // !!!UNDONE - no persistant game state that allows us to track these two. 

	case AITRIGGER_SQUADMEMBERDIE:
		break;
	case AITRIGGER_SQUADLEADERDIE:
		break;
*/
	case AITRIGGER_HEARWORLD:
		if (m_afConditions & bits_COND_HEAR_SOUND && m_afSoundTypes & bits_SOUND_WORLD)
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_HEARPLAYER:
		if (m_afConditions & bits_COND_HEAR_SOUND && m_afSoundTypes & bits_SOUND_PLAYER)
		{
			fFireTarget = TRUE;
		}
		break;
	case AITRIGGER_HEARCOMBAT:
		if (m_afConditions & bits_COND_HEAR_SOUND && m_afSoundTypes & bits_SOUND_COMBAT)
		{
			fFireTarget = TRUE;
		}
		break;
	}

	if (fFireTarget)
	{
		// fire the target, then set the trigger conditions to NONE so we don't fire again
		ALERT(at_aiconsole, "AI Trigger Fire Target\n");
		FireTargets(STRING(m_iszTriggerTarget), this, this, USE_TOGGLE, 0);
		m_iTriggerCondition = AITRIGGER_NONE;
		return TRUE;
	}

	return FALSE;
}

// From Classic's server/func_break.cpp:281
void CBreakable::MaterialSoundRandom(edict_t *pEdict, Materials soundMaterial, float volume)
{
	const char **pSoundList;
	int soundCount = 0;

	pSoundList = MaterialSoundList(soundMaterial, soundCount);

	if (soundCount)
		EMIT_SOUND(pEdict, CHAN_BODY, pSoundList[RANDOM_LONG(0, soundCount - 1)], volume, 1.0);
}

// From Classic's server/Half-life/util.cpp:975
void UTIL_MakeAimVectors(const Vector &vecAngles)
{
	float rgflVec[3];
	vecAngles.CopyToArray(rgflVec);
	rgflVec[0] = -rgflVec[0];
	MAKE_VECTORS(rgflVec);
}

// From Classic's server/Half-life/util.cpp:1323
void UTIL_TraceHull(const Vector &vecStart, const Vector &vecEnd, IGNORE_MONSTERS igmon, int hullNumber, edict_t *pentIgnore, TraceResult *ptr)
{
	TRACE_HULL(vecStart, vecEnd, (igmon == ignore_monsters ? TRUE : FALSE), hullNumber, pentIgnore, ptr);
}

// From Classic's server/Half-life/subs.cpp:223
void CBaseDelay ::SUB_UseTargets(CBaseEntity *pActivator, USE_TYPE useType, float value)
{
	//
	// exit immediatly if we don't have a target or kill target
	//
	//Thothie OCT2007a - FStringNull(pev->target) does not seem to be working
	if (!pev->target && !m_iszKillTarget)
		return;

	//
	// check for a delay
	//
	if (m_flDelay != 0)
	{
		// create a temp object to fire at a later time
		CBaseDelay *pTemp = GetClassPtr((CBaseDelay *)NULL);
		pTemp->pev->classname = MAKE_STRING("DelayedUse");

		pTemp->pev->nextthink = gpGlobals->time + m_flDelay;

		pTemp->SetThink(&CBaseDelay::DelayThink);

		// Save the useType
		pTemp->pev->button = (int)useType;
		pTemp->m_iszKillTarget = m_iszKillTarget;
		pTemp->m_flDelay = 0; // prevent "recursion"
		pTemp->pev->target = pev->target;
		pTemp->pev->enemy = edict(); //Used like owner, but owner is taken

		// HACKHACK
		// This wasn't in the release build of Half-Life.  We should have moved m_hActivator into this class
		// but changing member variable hierarchy would break save/restore without some ugly code.
		// This code is not as ugly as that code
		if (pActivator && pActivator->IsPlayer()) // If a player activates, then save it
		{
			pTemp->pev->owner = pActivator->edict();
		}
		else
		{
			pTemp->pev->owner = NULL;
		}

		return;
	}

	//
	// kill the killtargets
	//

	if (m_iszKillTarget)
	{
		edict_t *pentKillTarget = NULL;

		ALERT(at_aiconsole, "KillTarget: %s\n", STRING(m_iszKillTarget));
		pentKillTarget = FIND_ENTITY_BY_TARGETNAME(NULL, STRING(m_iszKillTarget));
		while (!FNullEnt(pentKillTarget))
		{
			UTIL_Remove(CBaseEntity::Instance(pentKillTarget));

			ALERT(at_aiconsole, "killing %s\n", STRING(pentKillTarget->v.classname));
			pentKillTarget = FIND_ENTITY_BY_TARGETNAME(pentKillTarget, STRING(m_iszKillTarget));
		}
	}

	//
	// fire targets
	//
	if (!FStringNull(pev->target))
	{
		FireTargets(STRING(pev->target), pActivator, this, useType, value);
	}
}

// From Classic's server/Half-life/subs.cpp:326
CBaseEntity *CBaseDelay::GetSelf()
{
	if (pev->enemy)
		return CBaseEntity::Instance(pev->enemy);
	return this;
}

// From Classic's server/Half-life/monsters.cpp:197
void CBaseMonster ::Listen(void)
{
	int iSound;
	int iMySounds;
	float hearingSensitivity;
	CSound *pCurrentSound;

	m_iAudibleList = SOUNDLIST_EMPTY;
	ClearConditions(bits_COND_HEAR_SOUND | bits_COND_SMELL | bits_COND_SMELL_FOOD);
	m_afSoundTypes = 0;

	iMySounds = ISoundMask();

	if (m_pSchedule)
	{
		//!!!WATCH THIS SPOT IF YOU ARE HAVING SOUND RELATED BUGS!
		// Make sure your schedule AND personal sound masks agree!
		iMySounds &= m_pSchedule->iSoundMask;
	}

	iSound = CSoundEnt::ActiveList();

	// UNDONE: Clear these here?
	ClearConditions(bits_COND_HEAR_SOUND | bits_COND_SMELL_FOOD | bits_COND_SMELL);
	hearingSensitivity = HearingSensitivity();

	while (iSound != SOUNDLIST_EMPTY)
	{
		pCurrentSound = CSoundEnt::SoundPointerForIndex(iSound);

		if (!pCurrentSound)
			break;

		if (pCurrentSound &&
			(pCurrentSound->m_iType & iMySounds) &&
			(pCurrentSound->m_vecOrigin - EarPosition()).Length() <= pCurrentSound->m_iVolume * hearingSensitivity)

		//if ( ( g_pSoundEnt->m_SoundPool[ iSound ].m_iType & iMySounds ) && ( g_pSoundEnt->m_SoundPool[ iSound ].m_vecOrigin - EarPosition()).Length () <= g_pSoundEnt->m_SoundPool[ iSound ].m_iVolume * hearingSensitivity )
		{
			// the monster cares about this sound, and it's close enough to hear.
			//g_pSoundEnt->m_SoundPool[ iSound ].m_iNextAudible = m_iAudibleList;
			pCurrentSound->m_iNextAudible = m_iAudibleList;

			if (pCurrentSound->FIsSound())
			{
				// this is an audible sound.
				SetConditions(bits_COND_HEAR_SOUND);
			}
			else
			{
				// if not a sound, must be a smell - determine if it's just a scent, or if it's a food scent
				//				if ( g_pSoundEnt->m_SoundPool[ iSound ].m_iType & ( bits_SOUND_MEAT | bits_SOUND_CARCASS ) )
				if (pCurrentSound->m_iType & (bits_SOUND_MEAT | bits_SOUND_CARCASS))
				{
					// the detected scent is a food item, so set both conditions.
					// !!!BUGBUG - maybe a virtual function to determine whether or not the scent is food?
					SetConditions(bits_COND_SMELL_FOOD);
					SetConditions(bits_COND_SMELL);
				}
				else
				{
					// just a normal scent.
					SetConditions(bits_COND_SMELL);
				}
			}

			//			m_afSoundTypes |= g_pSoundEnt->m_SoundPool[ iSound ].m_iType;
			m_afSoundTypes |= pCurrentSound->m_iType;

			m_iAudibleList = iSound;
		}

		//		iSound = g_pSoundEnt->m_SoundPool[ iSound ].m_iNext;
		iSound = pCurrentSound->m_iNext;
	}
}

// From Classic's server/Half-life/monsters.cpp:306
void CBaseMonster ::Look(int iDistance)
{

	//startdbg;

	int iSighted = 0;

	// DON'T let visibility information from last frame sit around!
	ClearConditions(bits_COND_SEE_HATE | bits_COND_SEE_DISLIKE | bits_COND_SEE_ENEMY | bits_COND_SEE_FEAR | bits_COND_SEE_NEMESIS | bits_COND_SEE_CLIENT);

	m_pLink = NULL;

	CBaseEntity *pSightEnt = NULL; // the current visible entity that we're dealing with

	// See no evil if prisoner is set
	if (!FBitSet(pev->spawnflags, SF_MONSTER_PRISONER))
	{
		CBaseEntity *pList[100];

		Vector delta = Vector(iDistance, iDistance, iDistance);

		// Find only monsters/clients in box, NOT limited to PVS
		//dbg("Entities in box");
		int count = UTIL_EntitiesInBox(pList, 100, pev->origin - delta, pev->origin + delta, FL_CLIENT | FL_MONSTER);
		for (int i = 0; i < count; i++)
		{
			//dbg("Assign ent Pre");
			if (!pList[i])
				continue;
			//dbg("Assign ent Post");
			//ALERT ( at_aiconsole, "scanning %i = %s\n", i,pList[i]->DisplayName() );
			pSightEnt = pList[i];
			// !!!temporarily only considering other monsters and clients, don't see prisoners
			if (pSightEnt != this &&
				!FBitSet(pSightEnt->pev->spawnflags, SF_MONSTER_PRISONER) &&
				pSightEnt->pev->health > 0)
			{
				//dbg("First if");
				// the looker will want to consider this entity
				// don't check anything else about an entity that can't be seen, or an entity that you don't care about.
				if (IRelationship(pSightEnt) != R_NO && FInViewCone(pSightEnt) && !FBitSet(pSightEnt->pev->flags, FL_NOTARGET) && FVisible(pSightEnt))
				{
					if (pSightEnt->IsPlayer())
					{
						if (pev->spawnflags & SF_MONSTER_WAIT_TILL_SEEN)
						{
							CBaseMonster *pClient;

							pClient = pSightEnt->MyMonsterPointer();
							// don't link this client in the list if the monster is wait till seen and the player isn't facing the monster
							if (pSightEnt && !pClient->FInViewCone(this))
							{
								// we're not in the player's view cone.
								continue;
							}
							else
							{
								// player sees us, become normal now.
								pev->spawnflags &= ~SF_MONSTER_WAIT_TILL_SEEN;
							}
						}

						// if we see a client, remember that (mostly for scripted AI)
						iSighted |= bits_COND_SEE_CLIENT;
					}

					pSightEnt->m_pLink = m_pLink;
					m_pLink = pSightEnt;

					if (pSightEnt == m_hEnemy)
					{
						// we know this ent is visible, so if it also happens to be our enemy, store that now.
						iSighted |= bits_COND_SEE_ENEMY;
					}

					// don't add the Enemy's relationship to the conditions. We only want to worry about conditions when
					// we see monsters other than the Enemy.
					switch (IRelationship(pSightEnt))
					{
					case R_NM:
						iSighted |= bits_COND_SEE_NEMESIS;
						break;
					case R_HT:
						iSighted |= bits_COND_SEE_HATE;
						break;
					case R_DL:
						iSighted |= bits_COND_SEE_DISLIKE;
						break;
					case R_FR:
						iSighted |= bits_COND_SEE_FEAR;
						break;
					case R_AL:
						break;
					default:
						//Master Sword - don't show this error
						//ALERT ( at_aiconsole, "%s can't assess %s\n", STRING(pev->classname), STRING(pSightEnt->pev->classname ) );
						break;
					}
				}
			}
		}
	}

	//dbg("SetConditions");
	SetConditions(iSighted);

	//enddbg;
}

// From Classic's server/Half-life/monsters.cpp:2959
void CBaseMonster ::KeyValue(KeyValueData *pkvd)
{
	if (FStrEq(pkvd->szKeyName, "TriggerTarget"))
	{
		m_iszTriggerTarget = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "TriggerCondition"))
	{
		m_iTriggerCondition = atoi(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else
	{
		CBaseToggle::KeyValue(pkvd);
	}
}

// From Classic's server/Half-life/util.cpp:361
float UTIL_AngleMod(float a)
{
	if (a < 0)
	{
		a = a + 360 * ((int)(a / 360) + 1);
	}
	else if (a >= 360)
	{
		a = a - 360 * ((int)(a / 360));
	}
	// a = (360.0/65536) * ((int)(a*(65536/360.0)) & 65535);
	return a;
}

// From Classic's server/Half-life/util.cpp:375
float UTIL_AngleDiff(float destAngle, float srcAngle)
{
	float delta;

	delta = destAngle - srcAngle;
	if (destAngle > srcAngle)
	{
		if (delta >= 180)
			delta -= 360;
	}
	else
	{
		if (delta <= -180)
			delta += 360;
	}
	return delta;
}
// From Classic's server/Half-life/monsters.cpp:420
int CBaseMonster ::ISoundMask(void)
{
	return bits_SOUND_WORLD |
		   bits_SOUND_COMBAT |
		   bits_SOUND_PLAYER;
}

// From Classic's server/Half-life/monsters.cpp:1229
void CBaseMonster ::SetActivity(Activity NewActivity)
{
	int iSequence;

	iSequence = LookupActivity(NewActivity);

	// Set to the desired anim, or default anim if the desired is not present
	if (iSequence > ACTIVITY_NOT_AVAILABLE)
	{
		if (pev->sequence != iSequence || !m_fSequenceLoops)
		{
			// don't reset frame between walk and run
			if (!(m_Activity == ACT_WALK || m_Activity == ACT_RUN) || !(NewActivity == ACT_WALK || NewActivity == ACT_RUN))
				pev->frame = 0;
		}

		pev->sequence = iSequence; // Set to the reset anim (if it's there)
		ResetSequenceInfo();
		SetYawSpeed();
	}
	else
	{
		// Not available try to get default anim
		//ALERT ( at_aiconsole, "%s has no sequence for act:%d\n", STRING(pev->classname), NewActivity );
		pev->sequence = 0; // Set to the reset anim (if it's there)
	}

	m_Activity = NewActivity; // Go ahead and set this so it doesn't keep trying when the anim is not present

	// In case someone calls this with something other than the ideal activity
	m_IdealActivity = m_Activity;
}
// From Classic's server/Half-life/util.cpp:1355
float UTIL_VecToYaw(const Vector &vec)
{
	return VEC_TO_YAW(vec);
}

// From Classic's server/Half-life/util.cpp:1920
BOOL UTIL_IsValidEntity(edict_t *pent)
{
	if (!pent || pent->free || (pent->v.flags & FL_KILLME))
		return FALSE;
	return TRUE;
}

// From Classic's server/Half-life/util.cpp:1514
void UTIL_BloodDrips(const Vector &origin, const Vector &direction, int color, int amount)
{
	if (!UTIL_ShouldShowBlood(color))
		return;

	if (color == DONT_BLEED || amount == 0)
		return;

	if (g_Language == LANGUAGE_GERMAN && color == BLOOD_COLOR_RED)
		color = 0;

#ifndef MSSCRIPT // msscript: TS is always a multiplayer game
	if (g_pGameRules->IsMultiplayer())
#endif
	{
		// scale up blood effect in multiplayer for better visibility
		amount *= 2;
	}

	if (amount > 255)
		amount = 255;

	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, origin);
	WRITE_BYTE(TE_BLOODSPRITE);
	WRITE_COORD(origin.x); // pos
	WRITE_COORD(origin.y);
	WRITE_COORD(origin.z);
	WRITE_SHORT(g_sModelIndexBloodSpray);	  // initial sprite model
	WRITE_SHORT(g_sModelIndexBloodDrop);	  // droplet sprite models
	WRITE_BYTE(color);						  // color index into host_basepal
	WRITE_BYTE(min(max(3, amount / 10), 16)); // size
	MESSAGE_END();
}

// From Classic's server/Half-life/util.cpp:1568
void UTIL_DecalTrace(TraceResult *pTrace, int decalNumber)
{
	short entityIndex;
	int index;
	int message;

	if (decalNumber < 0)
		return;

	index = gDecals[decalNumber].index;

	if (index < 0)
		return;

	if (pTrace->flFraction == 1.0)
		return;

	// Only decal BSP models
	if (pTrace->pHit)
	{
		CBaseEntity *pEntity = CBaseEntity::Instance(pTrace->pHit);
		if (pEntity && !pEntity->IsBSPModel())
			return;
		entityIndex = ENTINDEX(pTrace->pHit);
	}
	else
		entityIndex = 0;

	message = TE_DECAL;
	if (entityIndex != 0)
	{
		if (index > 255)
		{
			message = TE_DECALHIGH;
			index -= 256;
		}
	}
	else
	{
		message = TE_WORLDDECAL;
		if (index > 255)
		{
			message = TE_WORLDDECALHIGH;
			index -= 256;
		}
	}

	MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
	WRITE_BYTE(message);
	WRITE_COORD(pTrace->vecEndPos.x);
	WRITE_COORD(pTrace->vecEndPos.y);
	WRITE_COORD(pTrace->vecEndPos.z);
	WRITE_BYTE(index);
	if (entityIndex)
		WRITE_SHORT(entityIndex);
	MESSAGE_END();
}

// From Classic's func_break.cpp:188, the sounds MaterialSoundList gives
const char *CBreakable::pSoundsWood[] =
	{
		"debris/wood1.wav",
		"debris/wood2.wav",
		"debris/wood3.wav",
};

const char *CBreakable::pSoundsFlesh[] =
	{
		"debris/flesh1.wav",
		"debris/flesh2.wav",
		"debris/flesh3.wav",
		"debris/flesh5.wav",
		"debris/flesh6.wav",
		"debris/flesh7.wav",
};

const char *CBreakable::pSoundsMetal[] =
	{
		"debris/metal1.wav",
		"debris/metal2.wav",
		"debris/metal3.wav",
};

const char *CBreakable::pSoundsConcrete[] =
	{
		"debris/concrete1.wav",
		"debris/concrete2.wav",
		"debris/concrete3.wav",
};

const char *CBreakable::pSoundsGlass[] =
	{
		"debris/glass1.wav",
		"debris/glass2.wav",
		"debris/glass3.wav",
};


// From Classic's server/func_break.cpp:226
const char **CBreakable::MaterialSoundList(Materials precacheMaterial, int &soundCount)
{
	const char **pSoundList = NULL;

	switch (precacheMaterial)
	{
	case matWood:
		pSoundList = pSoundsWood;
		soundCount = ARRAYSIZE(pSoundsWood);
		break;
	case matFlesh:
		pSoundList = pSoundsFlesh;
		soundCount = ARRAYSIZE(pSoundsFlesh);
		break;
	case matComputer:
	case matUnbreakableGlass:
	case matGlass:
		pSoundList = pSoundsGlass;
		soundCount = ARRAYSIZE(pSoundsGlass);
		break;

	case matMetal:
		pSoundList = pSoundsMetal;
		soundCount = ARRAYSIZE(pSoundsMetal);
		break;

	case matCinderBlock:
	case matRocks:
		pSoundList = pSoundsConcrete;
		soundCount = ARRAYSIZE(pSoundsConcrete);
		break;

	case matCeilingTile:
	case matNone:
	default:
		soundCount = 0;
		break;
	}

	return pSoundList;
}

// From Classic's server/Half-life/subs.cpp:149
void CBaseDelay ::KeyValue(KeyValueData *pkvd)
{
	if (FStrEq(pkvd->szKeyName, "delay"))
	{
		m_flDelay = atof(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "killtarget"))
	{
		m_iszKillTarget = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else
	{
		CScriptedEnt::KeyValue(pkvd); //Master Sword - now scripted
	}
}

// From Classic's server/Half-life/subs.cpp:333
void CBaseDelay::DelayThink(void)
{
	CBaseEntity *pActivator = NULL;

	if (pev->owner != NULL) // A player activated this on delay
	{
		pActivator = CBaseEntity::Instance(pev->owner);
	}
	// The use type is cached (and stashed) in pev->button
	SUB_UseTargets(pActivator, (USE_TYPE)pev->button, 0);
	REMOVE_ENTITY(ENT(pev));
}

// From Classic's server/Half-life/subs.cpp:371
void CBaseToggle::KeyValue(KeyValueData *pkvd)
{
	if (FStrEq(pkvd->szKeyName, "lip"))
	{
		m_flLip = atof(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "wait"))
	{
		m_flWait = atof(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "master"))
	{
		m_sMaster = ALLOC_STRING(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else if (FStrEq(pkvd->szKeyName, "distance"))
	{
		m_flMoveDistance = atof(pkvd->szValue);
		pkvd->fHandled = TRUE;
	}
	else
		CBaseDelay::KeyValue(pkvd);
}
// From Classic's server/Half-life/util.cpp:1665
void UTIL_GunshotDecalTrace(TraceResult *pTrace, int decalNumber)
{
	if (decalNumber < 0)
		return;

	int index = gDecals[decalNumber].index;
	if (index < 0)
		return;

	if (pTrace->flFraction == 1.0)
		return;

	MESSAGE_BEGIN(MSG_PAS, SVC_TEMPENTITY, pTrace->vecEndPos);
	WRITE_BYTE(TE_GUNSHOTDECAL);
	WRITE_COORD(pTrace->vecEndPos.x);
	WRITE_COORD(pTrace->vecEndPos.y);
	WRITE_COORD(pTrace->vecEndPos.z);
	WRITE_SHORT((short)ENTINDEX(pTrace->pHit));
	WRITE_BYTE(index);
	MESSAGE_END();
}
// msscript: what is not copied
int CBaseMonster::Save(CSave &save) { return 0; } // TS saves nothing of the interpreter's entities
int CBaseMonster::Restore(CRestore &restore) { return 0; }
int CBaseDelay::Save(CSave &save) { return 0; }
int CBaseDelay::Restore(CRestore &restore) { return 0; }
int CBaseToggle::Save(CSave &save) { return 0; }
int CBaseToggle::Restore(CRestore &restore) { return 0; }
msstring ItemThinkProgress; // Classic's genericitem.cpp:1379: what an item was doing, for crash reports
CGenericItem *FindParryWeapon(CMSMonster *pMonster, int &iPlayerHand, int &iAttackNum) { return NULL; } // Classic's genericitem.cpp: no items in TS
int g_SummonedMonsters = 0; // Classic's client.cpp:53
DLL_GLOBAL bool g_fInPrecache = false; // Classic's world.cpp:437: true while the map's precaches are open (a monster spawned then only precaches)

// Half-Life's schedule AI (Classic's monsters.cpp, schedule.cpp, nodes.cpp): CBaseMonster declares it, and a
// Master Sword monster never runs it (CMSMonster::Think moves, looks and attacks by its scripts). Here only so
// the class is complete; each tells the console once if it is ever reached.
static void NotUsed(const char *pszName)
{
	static msstringlist Told;
	for (int i = 0; i < Told.size(); i++)
		if (Told[i] == pszName)
			return;
	Told.add(pszName);
	ALERT(at_console, "msscript: Half-Life's monster AI (%s) is not in the plugin\n", pszName);
}
void CBaseMonster::RunAI(void) { NotUsed("RunAI"); }
float CBaseMonster::ChangeYaw(int speed) { NotUsed("ChangeYaw"); return 0; }
void CBaseMonster::MonsterThink(void) { NotUsed("MonsterThink"); }
void CBaseMonster::MonsterInit(void) { NotUsed("MonsterInit"); }
void CBaseMonster::MonsterInitDead(void) { NotUsed("MonsterInitDead"); }
void CBaseMonster::StartMonster(void) { NotUsed("StartMonster"); }
CBaseEntity *CBaseMonster::BestVisibleEnemy(void) { NotUsed("BestVisibleEnemy"); return NULL; }
int CBaseMonster::CheckLocalMove(const Vector &vecStart, const Vector &vecEnd, CBaseEntity *pTarget, float *pflDist) { NotUsed("CheckLocalMove"); return 0; }
void CBaseMonster::MoveExecute(CBaseEntity *pTargetEnt, const Vector &vecDir, float flInterval) { NotUsed("MoveExecute"); }
BOOL CBaseMonster::ShouldAdvanceRoute(float flWaypointDist) { NotUsed("ShouldAdvanceRoute"); return FALSE; }
BOOL CBaseMonster::CheckRangeAttack1(float flDot, float flDist) { NotUsed("CheckRangeAttack1"); return FALSE; }
BOOL CBaseMonster::FBecomeProne(void) { NotUsed("FBecomeProne"); return FALSE; }
BOOL CBaseMonster::ShouldFadeOnDeath(void) { NotUsed("ShouldFadeOnDeath"); return FALSE; }
int CBaseMonster::IRelationship(CBaseEntity *pTarget) { NotUsed("IRelationship"); return 0; }
void CBaseMonster::HandleAnimEvent(MonsterEvent_t *pEvent) { NotUsed("HandleAnimEvent"); }
void CBaseMonster::Move(float flInterval) { NotUsed("Move"); }
BOOL CBaseMonster::CheckRangeAttack2(float flDot, float flDist) { NotUsed("CheckRangeAttack2"); return FALSE; }
BOOL CBaseMonster::CheckMeleeAttack1(float flDot, float flDist) { NotUsed("CheckMeleeAttack1"); return FALSE; }
BOOL CBaseMonster::CheckMeleeAttack2(float flDot, float flDist) { NotUsed("CheckMeleeAttack2"); return FALSE; }
Schedule_t * CBaseMonster::ScheduleFromName(const char *pName) { NotUsed("ScheduleFromName"); return NULL; }
void CBaseMonster::StartTask(Task_t *pTask) { NotUsed("StartTask"); }
void CBaseMonster::RunTask(Task_t *pTask) { NotUsed("RunTask"); }
Schedule_t * CBaseMonster::GetScheduleOfType(int Type) { NotUsed("GetScheduleOfType"); return NULL; }
Schedule_t * CBaseMonster::GetSchedule(void) { NotUsed("GetSchedule"); return NULL; }
int CBaseMonster::CanPlaySequence(BOOL fDisregardState, int interruptLevel) { NotUsed("CanPlaySequence"); return 0; }
void CBaseMonster::PlaySentence(const char *pszSentence, float duration, float volume, float attenuation) { NotUsed("PlaySentence"); }
void CBaseMonster::PlayScriptedSentence(const char *pszSentence, float duration, float volume, float attenuation, BOOL bConcurrent, CBaseEntity *pListener) { NotUsed("PlayScriptedSentence"); }
void CBaseMonster::SentenceStop(void) { NotUsed("SentenceStop"); }
MONSTERSTATE CBaseMonster::GetIdealState(void) { NotUsed("GetIdealState"); return MONSTERSTATE_NONE; }
void CBaseMonster::ReportAIState(void) { NotUsed("ReportAIState"); }
int CBaseMonster::CheckEnemy(CBaseEntity *pEnemy) { NotUsed("CheckEnemy"); return 0; }
BOOL CBaseMonster::FTriangulate(const Vector &vecStart, const Vector &vecEnd, float flDist, CBaseEntity *pTargetEnt, Vector *pApex) { NotUsed("FTriangulate"); return FALSE; }
BOOL CBaseMonster::BuildNearestRoute(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist) { NotUsed("BuildNearestRoute"); return FALSE; }
BOOL CBaseMonster::FindCover(Vector vecThreat, Vector vecViewOffset, float flMinDist, float flMaxDist) { NotUsed("FindCover"); return FALSE; }
BOOL CBaseMonster::FCanCheckAttacks(void) { NotUsed("FCanCheckAttacks"); return FALSE; }
int CBaseMonster::IgnoreConditions(void) { NotUsed("IgnoreConditions"); return 0; }
BOOL CBaseMonster::FValidateHintType(short sHint) { NotUsed("FValidateHintType"); return FALSE; }
BOOL CBaseMonster::FCanActiveIdle(void) { NotUsed("FCanActiveIdle"); return FALSE; }
CSound * CBaseMonster::PBestSound(void) { NotUsed("PBestSound"); return NULL; }
CSound * CBaseMonster::PBestScent(void) { NotUsed("PBestScent"); return NULL; }
void CBaseMonster::BarnacleVictimBitten(entvars_t *pevBarnacle) { NotUsed("BarnacleVictimBitten"); }
void CBaseMonster::BarnacleVictimReleased(void) { NotUsed("BarnacleVictimReleased"); }
Vector CBaseMonster::GetGunPosition(void) { NotUsed("GetGunPosition"); return g_vecZero; }
