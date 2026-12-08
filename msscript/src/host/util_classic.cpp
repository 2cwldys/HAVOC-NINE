// msscript: Classic's own helpers the interpreter calls, copied unchanged (GPLv3, as Classic). The ones that
// differ in TS (precache, blood decals, text messages) are in host.cpp.
#include "inc_weapondefs.h"
#include "logfile.h"
extern int gmsgTextMsg; // msscript: the game's TextMsg, found by the host

// From Classic's server/Half-life/util.cpp:1431
char *UTIL_VarArgs(char *format, ...)
{
	va_list argptr;
	static char string[1024];

	va_start(argptr, format);
	vsnprintf(string, sizeof(string), format, argptr);
	va_end(argptr);

	return string;
}

// From Classic's server/Half-life/util.cpp:567
CBaseEntity *UTIL_FindEntityByClassname(CBaseEntity *pStartEntity, const char *szName)
{
	return UTIL_FindEntityByString(pStartEntity, "classname", szName);
}

// From Classic's server/Half-life/util.cpp:551
CBaseEntity *UTIL_FindEntityByString(CBaseEntity *pStartEntity, const char *szKeyword, const char *szValue)
{
	edict_t *pentEntity;

	if (pStartEntity)
		pentEntity = pStartEntity->edict();
	else
		pentEntity = NULL;

	pentEntity = FIND_ENTITY_BY_STRING(pentEntity, szKeyword, szValue);

	if (!FNullEnt(pentEntity))
		return CBaseEntity::Instance(pentEntity);
	return NULL;
}

// From Classic's server/Half-life/util.cpp:603
CBaseEntity *UTIL_PlayerByIndex(int playerIndex)
{
	CBaseEntity *pPlayer = NULL;

	if (playerIndex > 0 && playerIndex <= gpGlobals->maxClients)
	{
		edict_t *pPlayerEdict = INDEXENT(playerIndex);
		if (pPlayerEdict && !pPlayerEdict->free)
		{
			pPlayer = CBaseEntity::Instance(pPlayerEdict);
		}
	}

	return pPlayer;
}

// From Classic's server/Half-life/util.cpp:1546
Vector UTIL_RandomBloodVector(void)
{
	Vector direction;

	direction.x = RANDOM_FLOAT(-1, 1);
	direction.y = RANDOM_FLOAT(-1, 1);
	direction.z = RANDOM_FLOAT(0, 1);

	return direction;
}

// From Classic's server/Half-life/util.cpp:393
Vector UTIL_VecToAngles(const Vector &vec)
{
	float rgflVecOut[3];
	VEC_TO_ANGLES(vec, rgflVecOut);
	return Vector(rgflVecOut);
}

// From Classic's server/Half-life/util.cpp:928
float UTIL_AvgHP()
{
	int total_valid_players = 0;
	bool flagged_invalid = false;
	float total_hp = 0;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pEntity = UTIL_PlayerByIndex(i);
		CBasePlayer *pPlayer = pEntity ? (CBasePlayer *)pEntity : NULL;
		if (pPlayer)
		{
			if (!pPlayer->IsActive())
			{
				flagged_invalid = true;
				continue;
			}
			else
			{
				++total_valid_players;
				total_hp = total_hp + pPlayer->MaxHP();
			}
		}
	}
	if (atoi(EngineFunc::CVAR_GetString("ms_central_enabled")) == 0)
	{
		float fakehp = atof(EngineFunc::CVAR_GetString("ms_fake_hp"));
		if (fakehp > 0)
			total_hp = fakehp;

		int icvar_getfakeplayers = atoi(EngineFunc::CVAR_GetString("ms_fake_players"));
		if (icvar_getfakeplayers > 0)
			total_valid_players = icvar_getfakeplayers;
	}
	float out = (total_hp / total_valid_players);
	if (out <= 0 && flagged_invalid)
		out = 1; //in case we flagged all the players invalid, dun wanna screw with mob spawns/chests
	else if (out < 0)
		out = 1; //redundancy, not sure how this wouldhappen
	return out;
}

// From Classic's server/Half-life/util.cpp:891
float UTIL_TotalHP()
{
	int total_valid_players = 0;
	bool flagged_invalid = false;
	float total_hp = 0;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pEntity = UTIL_PlayerByIndex(i);
		CBasePlayer *pPlayer = pEntity ? (CBasePlayer *)pEntity : NULL;
		if (pPlayer)
		{
			if (!pPlayer->IsActive())
			{
				flagged_invalid = true;
				continue;
			}
			else
			{
				++total_valid_players;
				total_hp = total_hp + pPlayer->MaxHP();
			}
		}
	}
	if (atoi(EngineFunc::CVAR_GetString("ms_central_enabled")) == 0)
	{
		float fakehp = atof(EngineFunc::CVAR_GetString("ms_fake_hp"));
		if (fakehp > 0)
			total_hp = fakehp;
	}

	if (total_hp <= 0 && flagged_invalid)
		total_hp = 1; //in case we flagged all the players invalid, dun wanna screw with mob spawns/chests
	else if (total_valid_players < 0)
		total_hp = 1; //redundancy, not sure how this wouldhappen
	return total_hp;
}

// From Classic's server/Half-life/util.cpp:409
int UTIL_EntitiesInBox(CBaseEntity **pList, int listMax, const Vector &mins, const Vector &maxs, int flagMask, int startIndex)
{
	//startdbg;

	//dbg("Recursion check"); //temporary
	if (startIndex >= gpGlobals->maxEntities) //End recursion if you have no more entities to search (shouldn't happen anyway) MiB Feb2008a
		return 0;

	edict_t *pEdict = g_engfuncs.pfnPEntityOfEntIndex(startIndex);
	CBaseEntity *pEntity;
	int count;

	count = 0;

	if (!pEdict || !GET_PRIVATE(pEdict)) //MAR2008b - attempt to fix the revenge of the chatbug (msscript: was pEdict->pvPrivateData, the game's object)
	{

		//Death to chatbug, etc!
		//MiB Feb2008 - Recursively call until you find a proper entity
		return UTIL_EntitiesInBox(pList, listMax, mins, maxs, flagMask, startIndex + 1);
		//return count;
	}

	for (int i = startIndex + 1; i < gpGlobals->maxEntities; i++, pEdict++) //MAR2008b - zapping neo-chatbug
	{
		if (pEdict->free || !GET_PRIVATE(pEdict)) //MAR2008b - zapping neo-chatbug (msscript: was pEdict->pvPrivateData, the game's object)
			continue;

		if (flagMask && !(pEdict->v.flags & flagMask) && !((flagMask & FL_MONSTER) && ((CBaseEntity *)GET_PRIVATE(pEdict))->IsStructure())) // Does it meet the criteria?
			continue;

		if (mins.x > pEdict->v.absmax.x ||
			mins.y > pEdict->v.absmax.y ||
			mins.z > pEdict->v.absmax.z ||
			maxs.x < pEdict->v.absmin.x ||
			maxs.y < pEdict->v.absmin.y ||
			maxs.z < pEdict->v.absmin.z)
			continue;

		//dbg("Sigh"); //temporary
		pEntity = CBaseEntity::Instance(pEdict);
		if (!pEntity)
			continue;

		pList[count] = pEntity;
		count++;

		if (count >= listMax)
			return count;
	}

	return count;

	//enddbg; //temporary

	//return -1; //temporary
}

// From Classic's server/Half-life/util.cpp:467
int UTIL_MonstersInSphere(CBaseEntity **pList, int listMax, const Vector &center, float radius, int startIndex)
{
	if (startIndex >= gpGlobals->maxEntities) //End recursion if you have no more entities to search (shouldn't happen anyway) MiB Feb2008a
		return 0;

	edict_t *pEdict = g_engfuncs.pfnPEntityOfEntIndex(startIndex);
	CBaseEntity *pEntity;
	int count;
	float distance, delta;

	count = 0;
	float radiusSquared = radius * radius;

	if (!pEdict || !GET_PRIVATE(pEdict)) //MAR2008b - zapping neo-chatbug (msscript: was pEdict->pvPrivateData, the game's object)
	{
		//Death to chatbug, etc!
		//MiB Feb2008 - Recursively call until you find a proper entity
		return UTIL_MonstersInSphere(pList, listMax, center, radius, startIndex + 1);
		//return count;
	}

	for (int i = startIndex + 1; i < gpGlobals->maxEntities; i++, pEdict++) //MAR2008b - zapping neo-chatbug
	{
		if (pEdict->free || !GET_PRIVATE(pEdict)) //MAR2008b - zapping neo-chatbug (msscript: was pEdict->pvPrivateData, the game's object)
			continue;

		if (!(pEdict->v.flags & (FL_CLIENT | FL_MONSTER)) && !((CBaseEntity *)GET_PRIVATE(pEdict))->IsStructure()) // Not a client/monster ?
			continue;

		// Use origin for X & Y since they are centered for all monsters
		// Now X
		delta = center.x - pEdict->v.origin.x; //(pEdict->v.absmin.x + pEdict->v.absmax.x)*0.5;
		delta *= delta;

		if (delta > radiusSquared)
			continue;
		distance = delta;

		// Now Y
		delta = center.y - pEdict->v.origin.y; //(pEdict->v.absmin.y + pEdict->v.absmax.y)*0.5;
		delta *= delta;

		distance += delta;
		if (distance > radiusSquared)
			continue;

		// Now Z
		delta = center.z - (pEdict->v.absmin.z + pEdict->v.absmax.z) * 0.5;
		delta *= delta;

		distance += delta;
		if (distance > radiusSquared)
			continue;

		pEntity = CBaseEntity::Instance(pEdict);
		if (!pEntity)
			continue;

		pList[count] = pEntity;
		count++;

		if (count >= listMax)
			return count;
	}

	return count;
}

// From Classic's server/Half-life/util.cpp:856
int UTIL_NumActivePlayers()
{
	int total_valid_players = 0;
	bool flagged_invalid = false;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pEntity = UTIL_PlayerByIndex(i);
		CBasePlayer *pPlayer = pEntity ? (CBasePlayer *)pEntity : NULL;
		if (pPlayer)
		{
			if (!pPlayer->IsActive())
			{
				flagged_invalid = true;
				continue;
			}
			else
			{
				++total_valid_players;
			}
		}
	}

	if (atoi(EngineFunc::CVAR_GetString("ms_central_enabled")) == 0)
	{
		int icvar_getfakeplayers = atoi(EngineFunc::CVAR_GetString("ms_fake_players"));
		if (icvar_getfakeplayers > 0)
			total_valid_players = icvar_getfakeplayers;
	}
	if (total_valid_players <= 0 && flagged_invalid)
		total_valid_players = 1; //in case we flagged all the players invalid, dun wanna screw with mob spawns/chests
	else if (total_valid_players < 0)
		total_valid_players = 1; //redundancy, not sure how this wouldhappen
	return total_valid_players;
}

// From Classic's server/Half-life/util.cpp:833
int UTIL_NumPlayers()
{
	int total_valid_players = 0;
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pEntity = UTIL_PlayerByIndex(i);
		CBasePlayer *pPlayer = pEntity ? (CBasePlayer *)pEntity : NULL;
		if (pPlayer)
		{
			++total_valid_players;
		}
	}

	if (atoi(EngineFunc::CVAR_GetString("ms_central_enabled")) == 0)
	{
		int icvar_getfakeplayers = atoi(EngineFunc::CVAR_GetString("ms_fake_players"));
		if (icvar_getfakeplayers > 0)
			total_valid_players = icvar_getfakeplayers;
	}
	//shouldn't need an invalidated flag here, shouldn't be possible to come up with a false zero
	return total_valid_players;
}

// From Classic's server/Half-life/util.cpp:1488
int UTIL_PointContents(const Vector &vec)
{
	return POINT_CONTENTS(vec);
}

// From Classic's server/Half-life/util.cpp:1221
void ClientPrint(entvars_t *client, int msg_dest, const char *msg_name, const char *param1, const char *param2, const char *param3, const char *param4)
{
	MESSAGE_BEGIN(MSG_ONE, gmsgTextMsg, NULL, client);
	WRITE_BYTE(msg_dest);
	WRITE_STRING(msg_name);

	if (param1)
		WRITE_STRING(param1);
	if (param2)
		WRITE_STRING(param2);
	if (param3)
		WRITE_STRING(param3);
	if (param4)
		WRITE_STRING(param4);

	MESSAGE_END();
}

// From Classic's server/Half-life/util.cpp:1493
void UTIL_BloodStream(const Vector &origin, const Vector &direction, int color, int amount)
{
	if (!UTIL_ShouldShowBlood(color))
		return;

	if (g_Language == LANGUAGE_GERMAN && color == BLOOD_COLOR_RED)
		color = 0;

	MESSAGE_BEGIN(MSG_PVS, SVC_TEMPENTITY, origin);
	WRITE_BYTE(TE_BLOODSTREAM);
	WRITE_COORD(origin.x);
	WRITE_COORD(origin.y);
	WRITE_COORD(origin.z);
	WRITE_COORD(direction.x);
	WRITE_COORD(direction.y);
	WRITE_COORD(direction.z);
	WRITE_BYTE(color);
	WRITE_BYTE(min(amount, 255));
	MESSAGE_END();
}

// From Classic's server/Half-life/util.cpp:997
void UTIL_EmitAmbientSound(edict_t *entity, const Vector &vecOrigin, const char *samp, float vol, float attenuation, int fFlags, int pitch)
{
	float rgfl[3];
	vecOrigin.CopyToArray(rgfl);

	if (samp && *samp == '!')
	{
		char name[32];
		if (SENTENCEG_Lookup(samp, name) >= 0)
			EMIT_AMBIENT_SOUND(entity, rgfl, name, vol, attenuation, fFlags, pitch);
	}
	else
		EMIT_AMBIENT_SOUND(entity, rgfl, samp, vol, attenuation, fFlags, pitch);
}

// From Classic's server/Half-life/util.cpp:1896
void UTIL_Remove(CBaseEntity *pEntity)
{
	if (!pEntity)
		return;

#ifdef VALVE_DLL
	msstring thoth_class = STRING(pEntity->pev->classname);
	if (thoth_class.contains("msarea_monsterspawn") || thoth_class.contains("ms_monsterspawn"))
	{
		CBaseEntity *pGameMasterEnt = UTIL_FindEntityByString(NULL, "netname", msstring("\xef\xbf\xbd") + "game_master");
		IScripted *pGMScript = pGameMasterEnt ? pGameMasterEnt->GetScripted() : NULL;
		msstringlist Parameters;
		Parameters.add(EntToString(pEntity));
		//Print("Zomg a mosnterspawn werz removed wrong!");
		if (pGMScript)
			pGMScript->CallScriptEvent("game_monsterspawn_removed", &Parameters);
	}
#endif

	pEntity->UpdateOnRemove();
	pEntity->pev->flags |= FL_KILLME;
	pEntity->pev->targetname = 0;
}

// From Classic's server/Half-life/util.cpp:1360
void UTIL_SetOrigin(entvars_t *pev, const Vector &vecOrigin)
{
	SET_ORIGIN(ENT(pev), vecOrigin);
}

// From Classic's server/Half-life/util.cpp:1350
void UTIL_SetSize(entvars_t *pev, const Vector &vecMin, const Vector &vecMax)
{
	SET_SIZE(ENT(pev), vecMin, vecMax);
}

// From Classic's server/Half-life/util.cpp:1313
void UTIL_TraceLine(const Vector &vecStart, const Vector &vecEnd, IGNORE_MONSTERS igmon, IGNORE_GLASS ignoreGlass, edict_t *pentIgnore, TraceResult *ptr)
{
	TRACE_LINE(vecStart, vecEnd, (igmon == ignore_monsters ? TRUE : FALSE) | (ignoreGlass ? 0x100 : 0), pentIgnore, ptr);
}

// From Classic's server/Half-life/util.cpp:1318
void UTIL_TraceLine(const Vector &vecStart, const Vector &vecEnd, IGNORE_MONSTERS igmon, edict_t *pentIgnore, TraceResult *ptr)
{
	TRACE_LINE(vecStart, vecEnd, (igmon == ignore_monsters ? TRUE : FALSE), pentIgnore, ptr);
}

// From Classic's server/Half-life/util.cpp:738
void Util_ScriptArray(CBaseEntity *pEntity, const char *array_operation, const char *array_name, const char *array_value)
{
	mslist<scriptarray_t> *ArrayList = &pEntity->scriptedArrays;
	msstring ArrName = array_name;
	int subIdx = -1;
	if (ArrName.contains(":"))
	{
		subIdx = atoi(ArrName.substr(ArrName.findchar(":") + 1));
		ArrName = ArrName.thru_char(":");
	}

	int idx = -1;
	for (int i = 0; i < ArrayList->size(); i++)
	{
		if ((*ArrayList)[i].Name == ArrName)
		{
			idx = i;
			break;
		}
	}

	if (idx == -1 && (strcmp(array_operation, "create") != 0))
	{
		Print("Error: Util_ScriptArray %s - array %s not found\n", array_operation, ArrName.c_str());
		return;
	}

	if (strcmp(array_operation, "create") == 0) //trying to create an existing array clears it instead
	{
		if (idx == -1)
		{
			scriptarray_t arr;
			arr.Name = ArrName;
			ArrayList->add(arr);
			return;
		}
		else
		{
			array_operation = "clear";
		}
	}

	if (strcmp(array_operation, "clear") == 0)
	{
		if ((*ArrayList)[idx].Vals.size() > 0)
		{
			for (int i = 0; i < (*ArrayList)[idx].Vals.size(); i++)
			{
				if ((*ArrayList)[idx].Vals.size())
					(*ArrayList)[idx].Vals.erase(0);
			}
		}
		else
		{
			Print("Warning: Util_ScriptArray %s - array %s already empty\n", array_operation, ArrName.c_str());
		}
		return;
	}

	if (strcmp(array_operation, "add") == 0)
	{
		(*ArrayList)[idx].Vals.add(array_value);
		return;
	}

	int array_size = (*ArrayList)[idx].Vals.size() - 1;

	if (strcmp(array_operation, "set") == 0)
	{
		if (subIdx < 0 || subIdx > array_size)
		{
			Print("Error: Util_ScriptArray %s - array %s has no index %i\n", array_operation, ArrName.c_str(), subIdx);
		}
		else
		{
			(*ArrayList)[idx].Vals[subIdx] = array_value;
		}
		return;
	}

	if (strcmp(array_operation, "del") == 0)
	{
		if (subIdx < 0 || subIdx > array_size)
		{
			Print("Error: Util_ScriptArray %s - array %s has no index %i\n", array_operation, ArrName.c_str(), subIdx);
		}
		else
		{
			(*ArrayList)[idx].Vals.erase(subIdx);
		}
		return;
	}
}

// From Classic's server/Half-life/util.cpp:535
CBaseEntity *UTIL_FindEntityInSphere(CBaseEntity *pStartEntity, const Vector &vecCenter, float flRadius)
{
	edict_t *pentEntity;

	if (pStartEntity)
		pentEntity = pStartEntity->edict();
	else
		pentEntity = NULL;

	pentEntity = FIND_ENTITY_IN_SPHERE(pentEntity, vecCenter, flRadius);

	if (!FNullEnt(pentEntity))
		return CBaseEntity::Instance(pentEntity);
	return NULL;
}

// From Classic's server/Half-life/util.cpp:572
CBaseEntity *UTIL_FindEntityByTargetname(CBaseEntity *pStartEntity, const char *szName)
{
	return UTIL_FindEntityByString(pStartEntity, "targetname", szName);
}

// From Classic's server/Half-life/util.cpp:970
void UTIL_MakeVectors(const Vector &vecAngles)
{
	MAKE_VECTORS(vecAngles);
}

// From Classic's server/Half-life/util.cpp:1470
BOOL UTIL_ShouldShowBlood(int color)
{
	if (color != DONT_BLEED)
	{
		if (color == BLOOD_COLOR_RED)
		{
			if (CVAR_GET_FLOAT("violence_hblood") != 0)
				return TRUE;
		}
		else
		{
			if (CVAR_GET_FLOAT("violence_ablood") != 0)
				return TRUE;
		}
	}
	return FALSE;
}

// From Classic's server/SVGlobals.cpp:372
int ALLOC_STRING(const char *szValue) //Master Sword - Keep track of all string allocations
{
	return (*g_engfuncs.pfnAllocString)(szValue);
}

// From Classic's server/Half-life/sound.cpp:1463
void EMIT_SOUND_DYN(edict_t *entity, int channel, const char *sample, float volume, float attenuation,
					int flags, float pitch)
{
	//if ( pitch != 100 ) Print("DEBUG: EMIT_SOUND_DYN pitch %f %i\n",pitch,(int)pitch);

	if (sample && *sample == '!')
	{
		char name[32];
		if (SENTENCEG_Lookup(sample, name) >= 0)
			EMIT_SOUND_DYN2(entity, channel, name, volume, attenuation, flags, pitch);
		else
			ALERT(at_aiconsole, "Unable to find %s in sentences.txt\n", sample);
	}
	else if (sample && strchr(sample, '.')) // msscript: only a file (a script's sound variable that was never set is its own name: Classic's client ignored it, TS's engine would warn)
		EMIT_SOUND_DYN2(entity, channel, sample, volume, attenuation, flags, pitch);
}

// From Classic's server/Half-life/subs.cpp:195
void FireTargets(const char *targetName, CBaseEntity *pActivator, CBaseEntity *pCaller, USE_TYPE useType, float value)
{
	edict_t *pentTarget = NULL;
	if (!targetName)
		return;

	if (strlen(targetName) < 1)
		return; //OCT2007a - attempting to strip null map events

	ALERT(at_aiconsole, "Firing: (%s)\n", targetName);

	for (;;)
	{
		pentTarget = FIND_ENTITY_BY_TARGETNAME(pentTarget, targetName);
		if (FNullEnt(pentTarget))
			break;

		CBaseEntity *pTarget = CBaseEntity::Instance(pentTarget);
		if (pTarget && !(pTarget->pev->flags & FL_KILLME)) // Don't use dying ents
		{
			ALERT(at_aiconsole, "Found: %s, firing (%s)\n", STRING(pTarget->pev->classname), targetName);
			pTarget->Use(pActivator, pCaller, useType, value);
		}
	}
}
