/***
*  ts_deadcorpse.cpp — RECONSTRUCTED CTSDeadCorpse (the fading death body).
*  Functional/source-faithful (see CLAUDE.md). Recovered from ts_i386.so:
*  CTSDeadCorpse (@0x7040c Spawn / @0x70460 WaitThink) + TSCreateDeadCorpse (@0x60234).
*
*  On death TS leaves a copy of the player's studio model frozen in its death pose, which
*  fades out over its lifetime and removes itself (so bodies don't pile up). The original
*  uses MOVETYPE_TOSS (@+0x108 = 6) so the body drops, and a 0.5s WaitThink that ramps the
*  render amount down. This is a faithful functional reconstruction.
***/
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "monsters.h"
#include "h9_gore.h"
#include "h9_instance.h" // H9Instance_Apart
#include "game.h" // h9_corpse_dm
#define H9UINFO_SERVER
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

class CTSDeadCorpse : public CBaseAnimating
{
public:
	void Spawn() override;
	void Precache() override {}            // @0x704fc — empty in the original
	void EXPORT WaitThink();               // @0x70460 — fade the body out, then remove
	// Corpse takes no damage: TraceAttack is a no-op (@0x70500).
	void TraceAttack(entvars_t *pevAttacker, float flDamage, Vector vecDir, TraceResult *ptr, int bitsDamageType) override {}
	int ObjectCaps() override { return FCAP_DONT_SAVE; } // @0x705d0 — 0x80000000

	float m_flRemoveTime = 0; // absolute time the body is fully gone (@+0x64)
	float m_flLifetime = 0;   // total lifetime, drives the fade rate (@+0x68)
};

LINK_ENTITY_TO_CLASS(deadcorpse, CTSDeadCorpse); // orig classname "deadcorpse" (matches weapons.cpp precache)

// @Spawn__13CTSDeadCorpse (@0x7040c decompile-exact) — ONLY arms the think; every field
// comes from TSCreateDeadCorpse.
void CTSDeadCorpse::Spawn()
{
	Precache();
	SetThink(&CTSDeadCorpse::WaitThink);
	pev->nextthink = gpGlobals->time + 0.5f;
}

// @WaitThink__13CTSDeadCorpse — every 0.5s: ramp renderamt toward 0 over ~2/3 the lifetime,
// then remove the body once the remove time passes.
void CTSDeadCorpse::WaitThink()
{
	pev->nextthink = gpGlobals->time + 0.5f;
	// H9: a plugin keeps the body until the game time in fuser1 (Apollo RP: what the dead player carried is in it); it fades over the last ten seconds then
	if (pev->fuser1 > 0)
	{
		m_flRemoveTime = pev->fuser1;
		m_flLifetime = 15.0f;
	}
	if (gpGlobals->time > m_flRemoveTime)
	{
		UTIL_Remove(this);
		return;
	}
	float span = m_flLifetime * 0.6666667f;
	if (span < 1.0f)
		span = 1.0f;
	float amt = ((m_flRemoveTime - gpGlobals->time) / span) * 255.0f;
	if (amt > 255.0f)
		amt = 255.0f;
	pev->renderamt = amt;
}

// H9: how long a body lies: h9_corpse_dm seconds (at least one) on a map of TS's own deathmatch (ts_), h9_corpse (TS's own was 10) everywhere else
float TSCorpseLife()
{
	if (0 == strnicmp(STRING(gpGlobals->mapname), "ts_", 3))
		return h9_corpse_dm.value < 1.0f ? 1.0f : h9_corpse_dm.value;
	return h9_corpse.value < 1.0f ? 1.0f : h9_corpse.value;
}

// H9: the look a body had, to the games that read it (the userinfo key _h9corpse): by the time one first sees the body, its slot may be
// anybody's or nobody's, and the game draws a body as the slot's player
int gmsgH9Corpse = 0; // registered in H9Gore_Messages

static void TellLook(CBasePlayer *pPlayer, CBaseEntity *pBody)
{
	if (gmsgH9Corpse == 0)
		return;
	char *info = g_engfuncs.pfnGetInfoKeyBuffer(pPlayer->edict());
	const char *model = g_engfuncs.pfnInfoKeyValue(info, "model");
	if (model == NULL || model[0] == 0 || strlen(model) > 30)
		return;
	const int top = atoi(g_engfuncs.pfnInfoKeyValue(info, "topcolor")), bottom = atoi(g_engfuncs.pfnInfoKeyValue(info, "bottomcolor"));
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		CBaseEntity *pEnt = UTIL_PlayerByIndex(i);
		if (pEnt == NULL || (pEnt->pev->flags & (FL_FAKECLIENT | FL_PROXY)) != 0)
			continue;
		const char *knows = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(pEnt->edict()), "_h9corpse");
		if (knows == NULL || knows[0] < '1' || H9Instance_Apart(pEnt->pev, pPlayer->pev))
			continue;
		MESSAGE_BEGIN(MSG_ONE, gmsgH9Corpse, NULL, pEnt->edict());
		WRITE_SHORT(ENTINDEX(pBody->edict()));
		WRITE_STRING(model);
		WRITE_BYTE(top & 255);
		WRITE_BYTE(bottom & 255);
		WRITE_BYTE(pPlayer->pev->skin & 255);
		WRITE_BYTE(pPlayer->pev->body & 255);
		MESSAGE_END();
	}
}

// @TSCreateDeadCorpse(player, lifetime) — spawn a corpse copying the player's death pose
// (model/origin/angles/sequence/frame/body/skin), fading over `lifetime` seconds.
CBaseEntity *TSCreateDeadCorpse(CBasePlayer *pPlayer, float lifetime)
{
	if ((pPlayer->pev->effects & EF_NODRAW) != 0)
		return NULL; // @0x70234 gate: no corpse off an already-hidden player
	H9Actor acts(pPlayer->edict()); // H9: a body of his instance
	CBaseEntity *pCorpse = CBaseEntity::Create("deadcorpse", pPlayer->pev->origin, pPlayer->pev->angles, NULL);
	if (!pCorpse)
		return NULL;

	CTSDeadCorpse *pBody = (CTSDeadCorpse *)pCorpse;
	pBody->m_flRemoveTime = gpGlobals->time + lifetime;
	pBody->m_flLifetime = lifetime;

	// @0x70234 decompile-exact: the corpse renders via the DEAD-PLAYER fx — renderfx 17
	// (kRenderFxDeadPlayer) with the player INDEX in rendercolor.x: the client draws the
	// body AS that player (the stock CopyToBodyQue mechanism; our plain model-copy corpse
	// never rendered — the round-8 instantly-vanishing body).
	pBody->pev->angles = pPlayer->pev->angles;
	pBody->pev->model = pPlayer->pev->model;           // string copied directly
	pBody->pev->modelindex = pPlayer->pev->modelindex; // copied directly (no SET_MODEL)
	pBody->pev->frame = pPlayer->pev->frame;
	pBody->pev->skin = pPlayer->pev->skin;             // H9: the skin family he wore, so a damaged mech (ts_mechwarrior.sma, ARP_H9Mech.sma) lies damaged
	pBody->pev->colormap = pPlayer->pev->colormap;
	pBody->pev->movetype = MOVETYPE_TOSS;
	pBody->pev->velocity = pPlayer->pev->velocity;     // FULL velocity (not halved)
	pBody->pev->flags = 0;
	pBody->pev->deadflag = pPlayer->pev->deadflag;
	pBody->pev->rendermode = kRenderTransColor;        // 1
	pBody->pev->rendercolor.x = (float)ENTINDEX(pPlayer->edict());
	pBody->pev->rendercolor.y = 0;
	pBody->pev->rendercolor.z = 0;
	pBody->pev->renderfx = kRenderFxDeadPlayer;        // 0x11
	pBody->pev->renderamt = 255.0f;
	pBody->pev->effects = pPlayer->pev->effects | EF_NOINTERP;
	pBody->pev->sequence = pPlayer->pev->sequence;
	pBody->pev->animtime = pPlayer->pev->animtime;     // the anim state carries (no freeze)
	UTIL_SetOrigin(pBody->pev, pPlayer->pev->origin);
	UTIL_SetSize(pBody->pev, pPlayer->pev->mins, pPlayer->pev->maxs);
	H9Gore_Corpse(pPlayer, pBody); // H9: it lacks what he lacks
	TellLook(pPlayer, pBody);
	return pBody;
}
