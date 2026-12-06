// msscript: TS's gunfire, for the monsters' ears (src/monsters/hearing.cpp). Two of the engine's functions are watched
// through Metamod: PrecacheEvent (afterwards: the index the engine gave TS's fire events at the map's start) and
// PlaybackEvent (each of TS's shots plays one: reTS's CTSGun fires events/fire.sc, akimbo guns events/firelinked.sc).
// Nothing is changed; the game's own calls go on as they were.
#include "inc_weapondefs.h"
// Classic's eiface.h makes DLLEXPORT __stdcall; Metamod's exports are __cdecl and exported
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>

void MSHear_EventPrecached(const char *pszName, unsigned short Index);
void MSHear_FireEvent(edict_t *pInvoker, unsigned short EventIndex, int iparam2);

static void PlaybackEvent(int flags, const edict_t *pInvoker, unsigned short eventindex, float delay, float *origin, float *angles, float fparam1,
						  float fparam2, int iparam1, int iparam2, int bparam1, int bparam2)
{
	MSHear_FireEvent(const_cast<edict_t *>(pInvoker), eventindex, iparam2);
	RETURN_META(MRES_IGNORED);
}
static unsigned short PrecacheEvent_Post(int type, const char *psz)
{
	MSHear_EventPrecached(psz, META_RESULT_ORIG_RET(unsigned short));
	RETURN_META_VALUE(MRES_IGNORED, 0);
}

static enginefuncs_t s_Eng, s_EngPost;
int MSGunfire_GetEngineFunctions(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion)
{
	if (!pengfuncsFromEngine || *interfaceVersion != ENGINE_INTERFACE_VERSION)
	{
		*interfaceVersion = ENGINE_INTERFACE_VERSION;
		return FALSE;
	}
	memset(&s_Eng, 0, sizeof(s_Eng));
	s_Eng.pfnPlaybackEvent = PlaybackEvent;
	memcpy(pengfuncsFromEngine, &s_Eng, sizeof(enginefuncs_t));
	return TRUE;
}
int MSGunfire_GetEngineFunctions_Post(enginefuncs_t *pengfuncsFromEngine, int *interfaceVersion)
{
	if (!pengfuncsFromEngine || *interfaceVersion != ENGINE_INTERFACE_VERSION)
	{
		*interfaceVersion = ENGINE_INTERFACE_VERSION;
		return FALSE;
	}
	memset(&s_EngPost, 0, sizeof(s_EngPost));
	s_EngPost.pfnPrecacheEvent = PrecacheEvent_Post;
	memcpy(pengfuncsFromEngine, &s_EngPost, sizeof(enginefuncs_t));
	return TRUE;
}
