// msscript: Classic's blows (DoDamage), damage gathering and blood, copied whole by tools/extract.mjs.
#include "inc_weapondefs.h"
#include "decals.h"
#include "Stats/statdefs.h"
#include "logfile.h"
#include "soundent.h"
#include "shielding.h" // combat shielding
const char *MSDamageWord(const char *pszType); // msworld.cpp: a damage type as the player reads it
const char *MSGunWord(const char *pszType, bool Gun); // msworld.cpp: a gun's pierce as "ballistic"

MULTIDAMAGE gMultiDamage; // Classic's weapons.cpp:70
DLL_GLOBAL short g_sModelIndexBloodDrop;  // Classic's weapons.cpp:62
DLL_GLOBAL short g_sModelIndexBloodSpray; // Classic's weapons.cpp:63

// From Classic's world.cpp:51. This must match the list in util.h
DLL_DECALLIST gDecals[] = {
	{"{shot1", 0},	   // DECAL_GUNSHOT1
	{"{shot2", 0},	   // DECAL_GUNSHOT2
	{"{shot3", 0},	   // DECAL_GUNSHOT3
	{"{shot4", 0},	   // DECAL_GUNSHOT4
	{"{shot5", 0},	   // DECAL_GUNSHOT5
	{"{lambda01", 0},  // DECAL_LAMBDA1
	{"{lambda02", 0},  // DECAL_LAMBDA2
	{"{lambda03", 0},  // DECAL_LAMBDA3
	{"{lambda04", 0},  // DECAL_LAMBDA4
	{"{lambda05", 0},  // DECAL_LAMBDA5
	{"{lambda06", 0},  // DECAL_LAMBDA6
	{"{scorch1", 0},   // DECAL_SCORCH1
	{"{scorch2", 0},   // DECAL_SCORCH2
	{"{blood1", 0},	   // DECAL_BLOOD1
	{"{blood2", 0},	   // DECAL_BLOOD2
	{"{blood3", 0},	   // DECAL_BLOOD3
	{"{blood4", 0},	   // DECAL_BLOOD4
	{"{blood5", 0},	   // DECAL_BLOOD5
	{"{blood6", 0},	   // DECAL_BLOOD6
	{"{yblood1", 0},   // DECAL_YBLOOD1
	{"{yblood2", 0},   // DECAL_YBLOOD2
	{"{yblood3", 0},   // DECAL_YBLOOD3
	{"{yblood4", 0},   // DECAL_YBLOOD4
	{"{yblood5", 0},   // DECAL_YBLOOD5
	{"{yblood6", 0},   // DECAL_YBLOOD6
	{"{break1", 0},	   // DECAL_GLASSBREAK1
	{"{break2", 0},	   // DECAL_GLASSBREAK2
	{"{break3", 0},	   // DECAL_GLASSBREAK3
	{"{bigshot1", 0},  // DECAL_BIGSHOT1
	{"{bigshot2", 0},  // DECAL_BIGSHOT2
	{"{bigshot3", 0},  // DECAL_BIGSHOT3
	{"{bigshot4", 0},  // DECAL_BIGSHOT4
	{"{bigshot5", 0},  // DECAL_BIGSHOT5
	{"{spit1", 0},	   // DECAL_SPIT1
	{"{spit2", 0},	   // DECAL_SPIT2
	{"{bproof1", 0},   // DECAL_BPROOF1
	{"{gargstomp", 0}, // DECAL_GARGSTOMP1,	// Gargantua stomp crack
	{"{smscorch1", 0}, // DECAL_SMALLSCORCH1,	// Small scorch mark
	{"{smscorch2", 0}, // DECAL_SMALLSCORCH2,	// Small scorch mark
	{"{smscorch3", 0}, // DECAL_SMALLSCORCH3,	// Small scorch mark
	{"{mommablob", 0}, // DECAL_MOMMABIRTH		// BM Birth spray
	{"{mommablob", 0}, // DECAL_MOMMASPLAT		// BM Mortar spray?? need decal
};

// What Classic's W_Precache (weapons.cpp:275) and CWorld::Precache (world.cpp:554) do for blows: the blood sprites
// (Half-Life's, which every TS player has) and the decals' numbers. Called at a map's start, while it precaches.
void MSHost_PrecacheCombat()
{
	g_sModelIndexBloodSpray = PRECACHE_MODEL("sprites/bloodspray.spr"); // initial blood
	g_sModelIndexBloodDrop = PRECACHE_MODEL("sprites/blood.spr");		// splattered blood
	for (int i = 0; i < ARRAYSIZE(gDecals); i++)
		gDecals[i].index = DECAL_INDEX(gDecals[i].name);
}

// From Classic's server/Weapons/weapons.cpp:104
void ClearMultiDamage(void)
{
	gMultiDamage.pEntity = NULL;
	gMultiDamage.amount = 0;
	gMultiDamage.type = 0;
}

// From Classic's server/Weapons/weapons.cpp:117
void ApplyMultiDamage(entvars_t *pevInflictor, entvars_t *pevAttacker)
{
	Vector vecSpot1; //where blood comes from
	Vector vecDir;	 //direction blood should go
	TraceResult tr;

	if (!gMultiDamage.pEntity)
		return;

	gMultiDamage.pEntity->TakeDamage(pevInflictor, pevAttacker, gMultiDamage.amount, gMultiDamage.type);
}

// From Classic's server/Weapons/weapons.cpp:132
void AddMultiDamage(entvars_t *pevInflictor, CBaseEntity *pEntity, float flDamage, int bitsDamageType)
{
	if (!pEntity)
		return;

	gMultiDamage.type |= bitsDamageType;

	if (pEntity != gMultiDamage.pEntity)
	{
		ApplyMultiDamage(pevInflictor, pevInflictor); // UNDONE: wrong attacker!
		gMultiDamage.pEntity = pEntity;
		gMultiDamage.amount = 0;
	}

	gMultiDamage.amount += flDamage;
}

// From Classic's server/Weapons/weapons.cpp:154
void SpawnBlood(Vector vecSpot, int bloodColor, float flDamage)
{
	UTIL_BloodDrips(vecSpot, g_vecAttackDir, bloodColor, (int)flDamage);
}

// From Classic's server/Weapons/weapons.cpp:159
int DamageDecal(CBaseEntity *pEntity, int bitsDamageType)
{
	if (!pEntity)
		return (DECAL_GUNSHOT1 + RANDOM_LONG(0, 4));

	return pEntity->DamageDecal(bitsDamageType);
}

// From Classic's server/Items/Shields/shield.cpp:9
void MSTraceLine(const Vector &vecSrc, const Vector &vecEnd, IGNORE_MONSTERS igmon, edict_t *pentIgnore, TraceResult &tr, int flags)
{
	startdbg; //Do exception handling on the traceline so if it fails
	bool fSolidShields = FBitSet(flags, MSTRACE_SOLIDSHIELDS) ? true : false;
	bool fEnlargeboxes = FBitSet(flags, MSTRACE_LARGEHITBOXES) ? true : false;
	bool fEnableCorpses = FBitSet(flags, MSTRACE_HITCORPSES) ? true : false;

	//G_SolidifyEnts( true, fSolidShields, fEnableCorpses, fEnlargeboxes );
	dbg("Call UTIL_TraceLine");
	UTIL_TraceLine(vecSrc, vecEnd, dont_ignore_monsters, pentIgnore, &tr); //At least the objects' bboxes will be cleaned up
	//G_SolidifyEnts( false, fSolidShields, fEnableCorpses, fEnlargeboxes );
	enddbg;
}

// From Classic's server/Weapons/giattack.cpp:1596
void DoDamage(damage_t &Damage, hitent_list &Hits)
{
	startdbg;
	//Find all valid targets
	//If AOE, hit all targets in area
	//If non-AOE, just hit the closest one in front of me
	dbg("Find Targets");
	//mslist<hitent_t> Hits;
	Hits.clearitems();

	if (FBitSet(Damage.iDamageType, DMG_DIRECT) && Damage.pDirectDmgTarget)
	{
		Hits.add(hitent_t(0, Damage.pDirectDmgTarget));
	}
	else if (Damage.flRange > 0)
	{
		CBaseEntity *pTarget = NULL, *pClosestHit = NULL;
		while ((pTarget = UTIL_FindEntityInSphere(pTarget, Damage.vecSrc, Damage.flRange)) != NULL)
		{
			if (pTarget->pev->takedamage == DAMAGE_NO || //Don't hurt world objects, godmode entities, or the entity I originally struck
				FBitSet(pTarget->pev->flags, FL_GODMODE) ||
				!pTarget->IsAlive() ||
				pTarget == Damage.pInflictor ||
				!pTarget->pev->model) //Special thing for the firewall spell
				continue;

			if (pTarget == Damage.pAttacker && !FBitSet(Damage.iDamageType, DMG_REFLECTIVE))
				continue; //Only hit the owner if damage is reflective

			TraceResult tr;
			dbg("Do radius Traceline");
			UTIL_TraceLine(Damage.vecSrc, pTarget->Center(), ignore_monsters, Damage.pInflictor->edict(), &tr);

			if (tr.flFraction < 1.0f)
				continue;

			float dist = (Damage.vecSrc - tr.vecEndPos).Length();

			if (!Damage.flAOERange) //Non-AOE
			{
				if (!Damage.pAttacker || Damage.pAttacker->FInViewCone(tr.vecEndPos, VIEW_FIELD_NARROW))
					if (!Hits.size() || Hits[0].Dist > dist)
					{
						Damage.outTraceResult = tr;
						hitent_t Hit(dist, pTarget);
						if (!Hits.size())
							Hits.add(Hit);
						else
							Hits[0] = Hit;
					}
			}
			else //AOE
			{
				float DmgRatio = 1.0f - (dist / Damage.flAOERange);
				if (DmgRatio <= 0)
					continue;

				damage_t RadiusDmg = Damage;
				RadiusDmg.vecEnd = pTarget->Center();
				RadiusDmg.flAOERange = RadiusDmg.flAOEAttn = 0.0f;	   //Ensure it doesn't don't do ranged damage again - would cause infinite loop
				RadiusDmg.flDamage *= pow(DmgRatio, Damage.flAOEAttn); //AOE Damage = Base Damage * [(1-[distance to target/maxrange]) ^ attenuation]
				SetBits(RadiusDmg.iDamageType, DMG_DIRECT);			   //Just do direct damage to this entity.  We've already check if its a valid ent
				RadiusDmg.pDirectDmgTarget = pTarget;
				CBaseEntity *pHit = DoDamage(RadiusDmg, pTarget);
				if (pHit)
					Hits.add(hitent_t(dist, pHit));
			}
		}
	}

	dbg("Damage Targets");
	if (!Damage.flAOERange)
	{
		if (Hits.size())
		{
			for (int h = 0; h < Hits.size(); h++)
			{
				//Thothie FEB2009 - critical crash fix - make sure attacker is alive when passing damage
				//- if he damages multiple targets while dead, it causes crash
				dbg("Damage Targets->DoDamage");
				CBaseEntity *pDmgEnt = Damage.pAttacker;
				//if ( pDmgEnt->IsAlive() ) DoDamage( Damage, Hits[h].pEntity );
				if (pDmgEnt)
				{
					if (!pDmgEnt->IsPlayer())
					{
						DoDamage(Damage, Hits[h].pEntity);
					}
					else
					{
						if (pDmgEnt->IsAlive())
							DoDamage(Damage, Hits[h].pEntity);
					}
				}
			}
		}
		else
		{
			dbg("Damage Targets->Tracelin");
			//Didn't hit any NPCs with a normal attack.  Do a traceline to hit worldmodels, breakables, etc.
			int trflags = MSTRACE_SOLIDSHIELDS;

			if (FBitSet(Damage.iDamageType, DMG_SIMPLEBBOX))
				gpGlobals->trace_flags |= FTRACE_SIMPLEBOX;
			else
				SetBits(trflags, MSTRACE_LARGEHITBOXES);

			if (Damage.pAttacker)
				SetBits(trflags, MSTRACE_HITCORPSES);
			MSTraceLine(Damage.vecSrc, Damage.vecEnd, dont_ignore_monsters, Damage.pAttacker ? Damage.pAttacker->edict() : NULL, Damage.outTraceResult, trflags);

			if ((Damage.outTraceResult.flFraction < 1.0f) && Damage.outTraceResult.pHit)
			{
				CBaseEntity *pHit = DoDamage(Damage, CBaseEntity::Instance(Damage.outTraceResult.pHit));
				if (pHit)
					Hits.add(hitent_t((Damage.vecEnd - Damage.vecSrc).Length() * Damage.outTraceResult.flFraction, pHit));
			}
			//BeamEffect( vecSrc, vecEnd, iBeam, 0, 0, 100, 10, 0, 255, 255, 255, 255, 20 );
		}
	}

	enddbg;
}

// From Classic's server/Weapons/giattack.cpp:1719

//MIB MAR2008a - massive changes
CBaseEntity *DoDamage(damage_t &Damage, CBaseEntity *pTarget)
{
	startdbg;
	dbg("Hit Target");

	if (FBitSet(Damage.iDamageType, DMG_NONE))
		return pTarget; //Don't do any damage, but target the ent

	CBaseEntity *pEntityAttacker = Damage.pAttacker;
	CBaseEntity *pEntityInflictor = Damage.pInflictor;

	char sz[256] = "";

	if (!pEntityAttacker)
		return NULL; //This happens with arrows sometimes... for some reason....

	CMSMonster *pAttMonster = pEntityAttacker->IsMSMonster() ? (CMSMonster *)pEntityAttacker : NULL;	//Attacking Monster	(Can be NULL)
	CBasePlayer *pPlayerAttacker = pEntityAttacker->IsPlayer() ? (CBasePlayer *)pEntityAttacker : NULL; //Attacking Player	(Can be NULL)
	CGenericItem *pItemInflictor = pEntityInflictor ? (pEntityInflictor->IsMSItem() ? (CGenericItem *)pEntityInflictor : NULL) : NULL;

	//This might be a summon, or other effect that is doing damage for the player...
	if (pAttMonster && !pPlayerAttacker)
	{ //if so, assign the player pointer correctly
		CBaseEntity *pExpOwner = pAttMonster->RetrieveEntity(ENT_EXPOWNER);
		if (pExpOwner && pExpOwner->IsPlayer())
			pPlayerAttacker = (CBasePlayer *)pExpOwner;
	}

	//bActualHit: Did the combination of luck&skill produce a hit?
	//bool fDidHit = FALSE, fHitWorld = TRUE, bActualHit = FALSE,
	//	fReportHit = FALSE, fDodged = FALSE;

	SetDebugProgress(ItemThinkProgress, "DoDamage - Check hit");
	bool fReportHit = false;
	Damage.AttackHit = false;

	CMSMonster *pVictim = NULL;

	int iAccuracyRoll = 0; MSRBENCH_BLOW_BEGIN //for the test bench: the blow as it came (tools/test/bench.cpp)
	if (pTarget)
	{
		SetDebugProgress(ItemThinkProgress, "DoDamage - Entity hit");
		//Hit an entity
		//Check if I can damage it
		Damage.AttackHit = pEntityAttacker->CanDamage(pTarget);
		fReportHit = false;

		if (pAttMonster && Damage.AttackHit)
		{
			//Hit a monster...
			fReportHit = true;

			pVictim = pTarget->IsMSMonster() ? (CMSMonster *)pTarget : NULL;

			if (pVictim && pVictim->IsAlive())
			{
				//If player is attacking himself, don't report
				if (pPlayerAttacker == pVictim)
					fReportHit = false;

				//Check if your horrid skill or bad luck made you miss:
				iAccuracyRoll = RANDOM_LONG(0, 99);
				if (iAccuracyRoll > Damage.flHitPercentage)
				{
					Damage.AttackHit = false;
					Damage.AttackHit = false;
				}
			}
			else
			{
				// Always hit world entities or dead bodies

				Damage.AttackHit = true;
				fReportHit = false;
			}
		}

		// A guard raised with a katana, a club or a machete takes a creature's blow whole, and all that comes with it
		if (Damage.AttackHit && pTarget->IsPlayer() && MSBlow_IsMelee(pEntityAttacker, Damage) && MSBlade_Stops(pTarget, pEntityAttacker, Damage.flDamage))
			Damage.AttackHit = fReportHit = false;

		SetDebugProgress(ItemThinkProgress, "DoDamage - Check if damage is dealt");
		bool fDodged = false;
		if (Damage.AttackHit) //check again, because it might have been canceled in game_damaged_other
		{
			//Hit sounds are now played from TraceAttack
			ClearMultiDamage();
			Damage.AccuracyRoll = (Damage.flHitPercentage - iAccuracyRoll);

			if (pEntityInflictor)
				pEntityInflictor->StoreEntity(pTarget, ENT_LASTSTRUCKBYME);
			if (pAttMonster)
			{
				pAttMonster->StoreEntity(pTarget, ENT_LASTSTRUCKBYME);
				static msstringlist Params;
				Params.clearitems();

				Params.add(EntToString(pTarget));
				Params.add(UTIL_VarArgs("%f", Damage.flDamage));
				Params.add(Damage.sDamageType.c_str());
				pAttMonster->CallScriptEvent("game_damaged_other", &Params);

				if (pItemInflictor)
				{
					msstring CallbackName = "game_damaged_other";
					if (Damage.ItemCallBackPrefix)
						CallbackName = *Damage.ItemCallBackPrefix + "_damaged_other";
					pItemInflictor->m_CurrentDamage = &Damage; //m_CurrentDamage used by script commands to change damage
					pItemInflictor->CallScriptEvent(CallbackName, &Params);
					pItemInflictor->m_CurrentDamage = NULL;
				}

				//Script decided to change or cancel damage from within game_damaged_other
				if (pAttMonster->m_ReturnData.len())
				{
					//Each script either sets a ratio of damage to be dealt or cancels the damage
					msstringlist DamageRatios;
					TokenizeString(pAttMonster->m_ReturnData, DamageRatios);
					for (int i = 0; i < DamageRatios.size(); i++)
					{
						if (DamageRatios[i] == "canceldamage")
						{
							Damage.AttackHit = false;
							fReportHit = false;
							pTarget = NULL;
							goto EndDamage; //Script canceled, skip the rest
						}

						Damage.flDamage *= atof(DamageRatios[i]);
					}
				}
			}

			//Cloth's training: more from a spell (CBasePlayer::ArmorSpellBonus)
			if (Damage.ExpUseProps && Damage.ExpStat == SKILL_SPELLCASTING && Damage.pAttacker && Damage.pAttacker->IsPlayer())
				Damage.flDamage *= ((CBasePlayer *)Damage.pAttacker)->ArmorSpellBonus();
			//A calling's passive (Heavy Hand, Steady Aim): more from a hit that teaches one of the calling's own skills
			if (Damage.ExpUseProps && Damage.pAttacker && Damage.pAttacker->IsPlayer())
				Damage.flDamage *= 1.0f + ((CBasePlayer *)Damage.pAttacker)->CallingPassive("damage", Damage.ExpStat) / 100.0f;

			//Critical hits: a spell's by Concentration, a weapon blow's by its skill (CBasePlayer::CritKindOf). A hit is
			//one or the other, by the skill it teaches, and is rolled for once. It comes after the scripts were told of
			//the hit (game_damaged_other, above: what answers a blow answers the plain blow) and before the one struck
			//takes it; what a crit says and gives back waits until the hit is known to have got through (CritLanded).
			int CritKind = -1;
			if (Damage.pAttacker && Damage.pAttacker->IsPlayer())
			{
				CBasePlayer *pCritPlayer = (CBasePlayer *)Damage.pAttacker;
				CritKind = pCritPlayer->CritKindOf(Damage, pTarget);
				if (CritKind >= 0)
				{
					Damage.CritRolled = true;
					Damage.Crit = pCritPlayer->CritRoll(CritKind, Damage.ExpStat);
					if (Damage.Crit)
						Damage.flDamage *= pCritPlayer->CritMultiplier(CritKind);
				}
			}

			//Deal Damage
			//===========
			dbg("Deal Damage->entvars_t");
			entvars_t *pevInflictor = Damage.pInflictor ? Damage.pInflictor->pev : NULL;
			entvars_t *pevAttacker = Damage.pAttacker ? Damage.pAttacker->pev : NULL;
			float flDamage = Damage.flDamage; MSRBENCH_BLOW_RAW //for the test bench: as it left the attacker, before anything of the one struck
			//Non-ranged attack
			dbg("Deal Damage->pTarget");
			if (!pTarget->IsMSMonster())
				flDamage = pTarget->TraceAttack(pevInflictor, pevAttacker, Damage.flDamage, gpGlobals->v_forward, &Damage.outTraceResult, Damage.iDamageType, Damage.AccuracyRoll);
			else
				flDamage = ((CMSMonster *)pTarget)->TraceAttack(Damage);

			SetDebugProgress(ItemThinkProgress, "DoDamage - Apply damage");
			if (flDamage > 0) // flDamage < 0 means monster dodged it
			{
				if (CritKind >= 0) //not parried, blocked or shrugged off: the roll made above is settled
					((CBasePlayer *)Damage.pAttacker)->CritLanded(CritKind);
				//A calling's passive (Prayer in the Blow): a weapon's blow landed on something alive gives back a share
				//of the mana pool. A weapon's blow is what could have been a weapon's crit (CritKindOf)
				if (CritKind == CBasePlayer::CRIT_WEAPON)
				{
					CBasePlayer *pBlowPlayer = (CBasePlayer *)Damage.pAttacker;
					pBlowPlayer->GiveManaBack(pBlowPlayer->MaxMP() * pBlowPlayer->CallingPassive("manablow", Damage.ExpStat) / 100.0f);
				}

				//MiB Mar2008a - Relocated exp assigning here so that armor and other
				//damage recalculations could be done (stops exp from parry and things
				//of that sort)
				dbg("Store XP for Attack");
				if (pPlayerAttacker &&				 //Only if player is attacking...
					pVictim && !pVictim->IsPlayer()) //Only when attacking monsters...
				{
					//Advance your skill based on monster difficulty and num of swings
					//Find the stat that increases from this attack
					dbg("StoreXP->Enter Conditional");
					int ExpStat = -1, ExpProp = -1;
					//MiB DEC2007a Pass XPSkill via DoDamage (replaced above comment block)
					dbg("StoreXP->Check_Item");
					if (Damage.ExpUseProps)
					{
						ExpStat = Damage.ExpStat;
						ExpProp = Damage.ExpProp;
					}
					else if (pPlayerAttacker->ActiveItem())
					{
						CGenericItem *pItem = pPlayerAttacker->ActiveItem();
						if (pItem->CurrentAttack)
						{
							ExpStat = pItem->CurrentAttack->StatExp;
							ExpProp = pItem->CurrentAttack->PropExp;
						}
					}

					if (ExpStat > -1 && ExpStat < SKILL_MAX_ATTACK) //the table below has a row per skill and no more
					{
						//float flActualDamage = min(Damage.flDamage,pVictim->m_HP); MiB Mar2008a - This shouldn't be needed anymore

						if (ExpProp < 0) //If ExpProp is negative, give the exp to a random property within ExpStat
						{
							dbg("StoreXP->FindStat");
							ExpProp = 0; //Default 0, in case the ExpStat is invalid
							CStat *pStat = pPlayerAttacker->FindStat(ExpStat);
							if (pStat)
								ExpProp = RANDOM_LONG(0, pStat->m_SubStats.size() - 1);
						}

						//MiB Mar2008a
						dbg("MiB->Get Correct Exp Value");
						//Keep track of the amount of total damage a player has done
						//So as to stop uber exp from regenerating monsters
						dbg("MiB->Get Correct Exp Value");
						/*float tmpTotalDmg = pVictim->m_PlayerDamage[(pPlayerAttacker->entindex()-1)].dmgInTotal;
						if( tmpTotalDmg + flDamage > pVictim->m_MaxHP )
						{
							flDamage = pVictim->m_MaxHP - tmpTotalDmg;
							pVictim->m_PlayerDamage[(pPlayerAttacker->entindex()-1)].dmgInTotal = pVictim->m_MaxHP;
						}
						else*/
						//MiB JUN2010_19 - Removed the above. Changing to have Exp be a percentage if they go over the MaxHP
						pVictim->m_PlayerDamage[(pPlayerAttacker->entindex() - 1)].dmgInTotal += flDamage;

						dbg("StoreXP->AddXP");
						if (ExpProp >= 0 && ExpProp < STATPROP_ALL_TOTAL)
							pVictim->m_PlayerDamage[(pPlayerAttacker->entindex() - 1)].dmg[ExpStat][ExpProp] += flDamage;
						//A caster is rarely hit: in cloth a spell's damage teaches Cloth as well, on top of what the spell earns
						if (ExpStat == SKILL_SPELLCASTING && pPlayerAttacker->WornArmorClass() == ARMOR_CLOTH)
							pVictim->m_PlayerDamage[(pPlayerAttacker->entindex() - 1)].dmg[SKILL_ARMORTRAINING][ARMOR_CLOTH] += flDamage * 0.25f; //ARMOR_SPELL_EXP_SHARE in player.cpp
					}
				}

				dbg("ApplyMultiDamage");
				//ALERT( at_console,"ApplyMultiDamage: %s \n",pPlayerAttacker->DisplayName());
				if (pevAttacker)
					ApplyMultiDamage(pevInflictor, pevAttacker); //Thothie FEB2009 - experimenting
			}
			else if (!flDamage && !Damage.pAttacker->IsPlayer())
			{
				//If monsters do 0 damage, just consider it not hitting
				//This also prevents orc archers arrows from sticking into
				//other orcs
				dbg("EndDamage");
				goto EndDamage;
			}
			else if (flDamage == -1)
			{
				dbg("NoDamage");
				ClearMultiDamage();
				fDodged = true;
				Damage.AttackHit = false;
			}
		}
		MSRBENCH_BLOW_END(pTarget, iAccuracyRoll, fDodged); if (pVictim) //the first is the test bench's: how the blow ended
			pVictim->Attacked(pEntityAttacker, Damage);

		//Report Damage
		//=============

		SetDebugProgress(ItemThinkProgress, "DoDamage - Report damage");
		if (fReportHit)
		{
			if (Damage.flDamage > 0)
			{
				char szStats[32], szDamage[32], szHitMiss[32];
				//Thothie JAN2013b_25 - elemental codes
				msstring dtype_code = Damage.sDamageType.c_str();
				// the element as the player reads it (MSDamageWord, msworld.cpp: fire thermal, cold cryo, lightning shock); a monster's
				// gunfire (its script's NPC_GUN_PIERCE 1) ballistic, its bites and claws pierce (MSGunWord)
				bool GunFire = pAttMonster && atoi(pAttMonster->GetFirstScriptVar("NPC_GUN_PIERCE")) > 0;
				const char *pszWord = MSDamageWord(MSGunWord(dtype_code, GunFire));
				char element_code[16] = "";
				if (pszWord[0])
					_snprintf(element_code, sizeof(element_code), " %s", pszWord);

				 strncpy(szDamage,  Damage.AttackHit ? UTIL_VarArgs(" %.1f%s damage.",  Damage.flDamage,  element_code) : "", sizeof(szDamage) );
				 strncpy(szHitMiss,  Damage.AttackHit ? (Damage.Crit ? "CRITICAL HIT!" : "HIT!") : (fDodged ? "PARRIED!" : "MISS!"), sizeof(szHitMiss) );
				 _snprintf(szStats, sizeof(szStats),  "(%i/%i)",  (100 - iAccuracyRoll),  int(100 - Damage.flHitPercentage) );

				if (pPlayerAttacker && !(pAttMonster && pAttMonster->m_ExpOwnerCredit)) //not the blows of a summoned monster counted for its caster (setexpowner)
				{
					 _snprintf(sz, sizeof(sz),  "You attack %s %s. %s %s%s",  							pTarget->DisplayPrefix.c_str(), //Thothie AUG2007b - display name prefix when attacking - thought it already did?
							pTarget->DisplayName(),
							szStats, szHitMiss, szDamage);
					pPlayerAttacker->SendEventMsg(HUDEVENT_ATTACK, sz);
				}
				if (pVictim && pVictim->IsPlayer() && pEntityAttacker && pVictim != pEntityAttacker)
				{
					CMSMonster *pMonster = (CMSMonster *)pEntityAttacker;
					CBasePlayer *pPlayer = (CBasePlayer *)pTarget;

					 _snprintf(sz, sizeof(sz),  "%s attacks you. %s %s%s",  							SPEECH::NPCName(pMonster, true),
							//pEntityAttacker->DisplayName(),
							szStats, szHitMiss, szDamage);
					if (MSShielding_Took(pPlayer, pEntityAttacker))
						strncat(sz, " Your shielding takes it.", sizeof(sz) - strlen(sz) - 1);
					pPlayer->SendEventMsg(HUDEVENT_ATTACKED, sz);
				}
			} //endif Damage.flDamage > 0
		}

		SetDebugProgress(ItemThinkProgress, "DoDamage - Countereffect");
		pTarget->CounterEffect(pEntityInflictor, 0, (void *)&Damage.flDamage);
		//if( fHitWorld )
		//{
		//	if( pTarget->MSProperties()&ITEM_SHIELD )
		//		pTarget->CounterEffect( MSInstance(ENT(pInflictor)), ITEM_SHIELD, (void *)&flDamage );
		//}

		// Make a decal
		if (!Damage.nodecal)
			DecalGunshot(&Damage.outTraceResult, BULLET_PLAYER_CROWBAR);

		if (pEntityAttacker)
		{
			float Range = 128 + Damage.flDamage * 90; //Min 128 units, and add 90 units for each dmg pt
			CSoundEnt::InsertSound(pEntityAttacker, "combat", Damage.outTraceResult.vecEndPos, Range, 0.3f, 0);
		}
	}

EndDamage:

	//Set some script variables
	dbg("Set post damage variables");
	if (pAttMonster)
	{
		Vector &EndPos = Damage.AttackHit ? Damage.outTraceResult.vecEndPos : Damage.vecEnd;

		static msstringlist Parameters;
		Parameters.clearitems();
		Parameters.add(Damage.AttackHit ? "1" : "0");
		Parameters.add(pTarget ? EntToString(pTarget) : "none");
		Parameters.add(VecToString(Damage.vecSrc));
		Parameters.add(VecToString(EndPos));
		Parameters.add(Damage.sDamageType.c_str());
		char szDamage[32];
		 strncpy(szDamage,  Damage.AttackHit ? UTIL_VarArgs(" %.1f damage.",  Damage.flDamage) : "0", sizeof(szDamage) );
		Parameters.add(szDamage);
		pAttMonster->CallScriptEvent("game_dodamage", &Parameters);
		if (Damage.dodamage_event.len() > 0)
		{
			msstring dmgevent = Damage.dodamage_event;
			dmgevent += "_dodamage";
			if (dmgevent.starts_with("*"))
			{
				dmgevent = dmgevent.substr(1);
				if (pItemInflictor)
					pItemInflictor->CallScriptEvent(dmgevent.c_str(), &Parameters);
			}
			else
			{
				pAttMonster->CallScriptEvent(dmgevent.c_str(), &Parameters);
			}
		}

		if (pItemInflictor)
		{
			msstring CallbackName = "game_dodamage";
			if (Damage.ItemCallBackPrefix)
				CallbackName = *Damage.ItemCallBackPrefix + "_dodamage";
			pItemInflictor->CallScriptEvent("game_dodamage", &Parameters);
		}
	}

	return pTarget;
	enddbg;
	return NULL;
}
// From Classic's weapons.cpp:167
void DecalGunshot(TraceResult *pTrace, int iBulletType)
{
	// Is the entity valid
	if (!UTIL_IsValidEntity(pTrace->pHit))
		return;

	if (VARS(pTrace->pHit)->solid == SOLID_BSP || VARS(pTrace->pHit)->movetype == MOVETYPE_PUSHSTEP)
	{
		CBaseEntity *pEntity = NULL;
		// Decal the wall with a gunshot
		if (!FNullEnt(pTrace->pHit))
			pEntity = CBaseEntity::Instance(pTrace->pHit);

		switch (iBulletType)
		{
		case BULLET_PLAYER_9MM:
		case BULLET_MONSTER_9MM:
		case BULLET_PLAYER_MP5:
		case BULLET_MONSTER_MP5:
		case BULLET_PLAYER_BUCKSHOT:
		case BULLET_PLAYER_357:
		default:
			// smoke and decal
			UTIL_GunshotDecalTrace(pTrace, DamageDecal(pEntity, DMG_BULLET));
			break;
		case BULLET_MONSTER_12MM:
			// smoke and decal
			UTIL_GunshotDecalTrace(pTrace, DamageDecal(pEntity, DMG_BULLET));
			break;
		case BULLET_PLAYER_CROWBAR:
			// wall decal
			UTIL_DecalTrace(pTrace, DamageDecal(pEntity, DMG_CLUB));
			break;
		}
	}
}
