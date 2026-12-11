// msscript: a cloaked player is seen by nothing msscript runs. Apollo RP's cloaking device (ARP_H9Cloak, docs\ARP_CLOAK.txt) and the Recon's
// .cloak of the match modes give their wearer one look, the sign every plugin reads (include\ApolloRP_H9Cloak.inc, h9_cloaked): the render
// mode kRenderTransTexture in the colour 40 120 255. While msscript_cloak_unseen is 1 (the default) its monsters, its faction soldiers and
// hunters, its citizens and shopkeepers neither pick a player with that look as a target nor keep him as one:
//   - a monster's sight passes over him (npcscript.cpp, the scan of what a monster sees);
//   - a guard does not take him for a foe, and hunters sent after him stand where they are while he is cloaked (guards.cpp);
//   - the mutants of the towns do not come for him (lurkers.cpp);
//   - a monster that was after him drops him here, twice a second (npcatk_clear_targets, as guards.cpp drops a foe).
// The cloak itself ends when he hurts a monster (eventlog.cpp says so to Apollo RP) or anything hurts him, and then he is seen again. What sees a
// place, so that a monster comes where nobody looks, still counts him; gunfire still scares the citizens, as it is heard.
//
//   msscript_cloak_unseen 0|1   (default 1) 0: monsters and soldiers see a cloaked player as anybody else
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "mshost.h"

CBaseEntity *MSHost_Entity(int idx);

static cvar_t s_Unseen = {"msscript_cloak_unseen", "1", FCVAR_SERVER};
static float s_Next;

bool MSHost_Cloaked(entvars_t *pev)
{
	return pev && FBitSet(pev->flags, FL_CLIENT) && pev->rendermode == kRenderTransTexture && pev->rendercolor == Vector(40, 120, 255) &&
		   CVAR_GET_FLOAT(s_Unseen.name) != 0;
}

void MSCloakSight_MapStart()
{
	s_Next = 0;
}

void MSCloakSight_Think()
{
	if (gpGlobals->time < s_Next)
		return;
	s_Next = gpGlobals->time + 0.5f;
	bool Any = false;
	for (int i = 1; i <= gpGlobals->maxClients && !Any; i++)
	{
		edict_t *pEdict = INDEXENT(i);
		Any = pEdict && !pEdict->free && MSHost_Cloaked(&pEdict->v);
	}
	if (!Any)
		return;
	for (int i = gpGlobals->maxClients + 1; i < gpGlobals->maxEntities && i < MSHOST_MAX_ENTS; i++)
	{
		CBaseEntity *pEnt = MSHost_Entity(i);
		if (!pEnt || !pEnt->IsMSMonster() || pEnt->IsPlayer() || INDEXENT(i)->free || !pEnt->IsAlive())
			continue;
		CMSMonster *pMonster = (CMSMonster *)pEnt;
		const char *pszTarget = pMonster->GetFirstScriptVar("NPCATK_TARGET");
		if (!pszTarget || !*pszTarget || !strcmp(pszTarget, "unset") || !strcmp(pszTarget, "NPCATK_TARGET"))
			continue;
		CBaseEntity *pTarget = pMonster->RetrieveEntity(pszTarget);
		if (!pTarget || !pTarget->IsPlayer() || !MSHost_Cloaked(pTarget->pev))
			continue;
		msstringlist Params;
		Params.add("cloaked");
		pMonster->CallScriptEvent("npcatk_clear_targets", &Params);
	}
}

void MSCloakSight_Register()
{
	CVAR_REGISTER(&s_Unseen);
}
