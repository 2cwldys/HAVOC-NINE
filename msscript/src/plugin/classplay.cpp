// msscript: what a character's class does in TS, on adventure maps only (the numbers are src/character/classes.cpp's).
// All of it server-side, on a loaded character with a class (a player choosing one, a bot, an older character not yet
// given a class: TS's own player):
//  - health: each life starts at the class's health, which is also the most a heal gives back (pev->max_health, which
//    TS sets to 100 at each spawn). TS sends health as a byte (TSHealth) and its HUD draws the number whole; only the
//    bar stops full at 100 (reTS cl_dll/ts_status.cpp);
//  - a monster's blow is the class's part of it (MSHost_PlayerTakeDamage, tsgame.cpp, after the armour's); a player's
//    is TS's own;
//  - move speed: TS's for what is carried (reTS's GetSpeedBySlots) times the class's, given as TS gives it
//    (pfnSetClientMaxspeed, which the client predicts from) and given again whenever TS sets its own (a weapon taken or
//    dropped: TS's SetPlayerSpeed). TS's own clamps at 330, so a class past it goes to the engine directly, and the
//    adventure raises sv_maxspeed to let it (restored as the map ends);
//  - the passives: an aura that heals the other players near (a class's own regeneration is off: health never comes back by
//    itself, the shield does, src/character/shieldcore.cpp), a
//    bullet's damage on a monster (MSEquip_HitDamage, equip.cpp);
//  - the player model: the class's for the armour worn (classes off: the plain one of the character's gender and base look), written into the player's "model" key as HAVOC 9's ARP_ForceModel writes a
//    faction's, checked once a second; the player's own goes back as the map ends;
//  - the starting kit of a new character, given and equipped as the inventory window's "use" does.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/classes.h"
#include "rets_api.h"
#include "../host/mshost.h"
#include "gearshare.h"

CBaseEntity *MSHost_Entity(int idx);
const rets_interface_t *MSPlugin_ReTS();
float MSAbility_SpeedScale(CBasePlayer *pPlayer); // abilities.cpp: the Recon's burst
float MSHeavy_SpeedScale(int idx); // heavies.cpp: stunned by a heavy mutant
float MSImplant_SpeedScale(CBasePlayer *pPlayer); // implants.cpp: an overload's stun, the passive implants' parts
float MSAbility_SpeedCeilingScale();
bool MSEquip_Use(CBasePlayer *pPlayer, int Cell, msstring &Said);
void MSEquip_GiveKit(CBasePlayer *pPlayer, int Class); // equip.cpp: the kit given, its guns rolled Worn, and equipped
void MSEquip_FillKit(CBasePlayer *pPlayer);			  // equip.cpp: an older character's empty weapon slots, once

#define HEAVY_SPEED_WEIGHED 0.85f // the Heavy's speed share off the adventure slots (classes.cpp's 0.76 assumes no weight)
#define TS_SPEED_MAX 330.0f // TS's SetPlayerSpeed clamps here, as server.cfg's sv_maxspeed
#define CLASS_TICK 1.0f		// regeneration and aura: whole health a second (TS resends a fractional health every frame)

struct classstate_t
{
	bool WasAlive;
	float LastHealth, LastHurt; // to tell when a player was last hurt
	int SpeedSet;				// the move speed last given (0: TS's own)
	char Own[32];				// the player's own model, before ours
	char Forced[32];			// the model written, "" when none
	void *pLooked;				// Apollo RP's maps: the player whose character's look was given (once, then it is Apollo RP's)
};
static classstate_t s_State[MAXPLAYERS + 1];
static float s_NextTick, s_NextModel, s_NextCvar;
static float s_OldMaxspeed = -1; // sv_maxspeed before the adventure raised it, -1 when it did not

static CBasePlayer *ClassPlayer(int idx)
{
	if (idx < 1 || idx > gpGlobals->maxClients || idx > MAXPLAYERS)
		return NULL;
	CBaseEntity *pEnt = MSHost_Entity(idx);
	return (pEnt && pEnt->IsPlayer()) ? (CBasePlayer *)pEnt : NULL;
}

static bool Alive(CBasePlayer *pPlayer)
{
	entvars_t *pev = pPlayer->pev;
	return pev->deadflag == DEAD_NO && pev->health > 0 && !pev->iuser1 && !(pev->effects & EF_NODRAW);
}

// The class that acts: a loaded character's on an adventure map
static int ClassOf(CBasePlayer *pPlayer)
{
	if (!pPlayer || !MSHost_Adventure() || pPlayer->m_CharacterState != CHARSTATE_LOADED)
		return MSCLASS_NONE;
	return MSClass_Of(pPlayer);
}

float MSClassFx_DamageTaken(CBasePlayer *pPlayer)
{
	int Class = ClassOf(pPlayer);
	return Class >= 0 ? g_MSClasses[Class].DamageTaken : 1.0f;
}

float MSClassFx_DamageDealt(CBasePlayer *pPlayer, int bitsDamageType)
{
	int Class = ClassOf(pPlayer);
	return Class >= 0 && (bitsDamageType & DMG_BULLET) ? g_MSClasses[Class].GunDamage : 1.0f;
}

// The class's health, full; without a class TS's 100
static void FullHealth(CBasePlayer *pPlayer, classstate_t &St)
{
	int Class = ClassOf(pPlayer);
	if (Class >= 0)
		pPlayer->pev->max_health = pPlayer->pev->health = g_MSClasses[Class].MaxHealth;
	else
	{
		pPlayer->pev->max_health = 100;
		pPlayer->pev->health = min(pPlayer->pev->health, 100.0f);
	}
	St.LastHealth = pPlayer->pev->health;
}

static void WriteModel(CBasePlayer *pPlayer, const char *pszModel)
{
	edict_t *pEdict = pPlayer->edict();
	g_engfuncs.pfnSetClientKeyValue(ENTINDEX(pEdict), g_engfuncs.pfnGetInfoKeyBuffer(pEdict), (char *)"model", (char *)pszModel);
}

// The look of the armour worn (MSClass_Model), kept on within a second of a change: a model the player sets is taken as their own and replaced again; without a class the
// model written goes back to their own
static void KeepModel(CBasePlayer *pPlayer, classstate_t &St)
{
	// Apollo RP's maps: the look is given once, as the character comes into play, and is then the player's own model to
	// Apollo RP, whose jobs' models, uniforms and disguises (ARP_ForceModel) go over it and give it back
	if (MSHost_Mode() == MSMODE_RP)
	{
		const char *pszLook = pPlayer->m_CharacterState == CHARSTATE_LOADED ? MSClass_Model(pPlayer) : "";
		if (St.pLooked == (void *)pPlayer || !pszLook[0])
			return;
		St.pLooked = pPlayer;
		WriteModel(pPlayer, pszLook);
		return;
	}
	// Apollo RP on an adventure map keeps this player's model: an admin's, a uniform's or the faction's (ARP_ForceModel, arp_h9_wears)
	const char *pszWears = CVAR_GET_STRING("arp_h9_wears");
	int idx = pPlayer->entindex();
	if (pszWears && (int)strlen(pszWears) >= idx && pszWears[idx - 1] == '1')
		return;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pPlayer->edict());
	const char *pszLive = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "model") : "";
	pszLive = pszLive ? pszLive : "";
	const char *pszWant = pPlayer->m_CharacterState == CHARSTATE_LOADED && MSHost_CharacterID(pPlayer).len() ? MSClass_Model(pPlayer) : "";
	if (!pszWant[0])
	{
		if (St.Forced[0] && !stricmp(pszLive, St.Forced) && St.Own[0])
			WriteModel(pPlayer, St.Own);
		St.Forced[0] = 0;
		return;
	}
	if (!stricmp(pszLive, pszWant))
		return;
	if (!St.Forced[0] || stricmp(pszLive, St.Forced))
		strncpy(St.Own, pszLive, sizeof(St.Own) - 1);
	strncpy(St.Forced, pszWant, sizeof(St.Forced) - 1);
	WriteModel(pPlayer, pszWant);
}

// The class's speed for what is carried, given whenever the game's differs (TS sets its own on every weapon taken or
// dropped). A class at TS's own speed is left to TS, once it has been given back
static void KeepSpeed(CBasePlayer *pPlayer, classstate_t &St)
{
	const rets_interface_t *pReTS = MSPlugin_ReTS();
	if (!pReTS || !pReTS->GetSpeedBySlots || !pReTS->SetPlayerSpeed)
		return;
	if (MSGear_Bound(pPlayer))
		return; // cuffed: ARP_JailMod slows him
	edict_t *pEdict = pPlayer->edict();
	int Class = ClassOf(pPlayer);
	float ClassMult = (Class >= 0 ? g_MSClasses[Class].Speed : 1.0f);
	if (Class == MSCLASS_HEAVY && MSHost_Mode() != MSMODE_ADVENTURE && MSHost_Mode() != MSMODE_SURVIVAL)
		ClassMult = HEAVY_SPEED_WEIGHED; // where carried weight still slows (Apollo RP's maps), the Heavy's old share
	float Mult = ClassMult * MSAbility_SpeedScale(pPlayer) * MSImplant_SpeedScale(pPlayer) * MSHeavy_SpeedScale(pPlayer->entindex());
	float Base = pReTS->GetSpeedBySlots(pEdict);
	if (Mult == 1.0f)
	{
		if (St.SpeedSet)
			pReTS->SetPlayerSpeed(pEdict, Base);
		St.SpeedSet = 0;
		return;
	}
	int Want = (int)(Base * Mult + 0.5f);
	float Ceiling = CVAR_GET_FLOAT("sv_maxspeed"); // the engine bounds the speed given by it (FWGS pfnSetClientMaxspeed)
	if (Ceiling > 0)
		Want = min(Want, (int)Ceiling);
	if ((int)(pPlayer->pev->maxspeed + 0.5f) != Want || St.SpeedSet != Want)
		g_engfuncs.pfnSetClientMaxspeed(pEdict, (float)Want);
	St.SpeedSet = Want;
}

// The fastest class's speed needs the engine's ceiling raised above TS's 330; the server's own comes back at the map's end
static float SpeedCeiling()
{
	float Most = 1.0f;
	for (int c = 0; c < MSCLASSES; c++)
		Most = max(Most, g_MSClasses[c].Speed);
	return (float)(int)(TS_SPEED_MAX * Most * MSAbility_SpeedCeilingScale() + 0.5f);
}

// Once a second: a class's regeneration once unhurt long enough, and the aura of any class that has one (the most
// generous one near counts, not their sum)
static void Tick()
{
	CBasePlayer *pPlayers[MAXPLAYERS + 1] = {};
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = ClassPlayer(idx);
		pPlayers[idx] = pPlayer && Alive(pPlayer) ? pPlayer : NULL;
	}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = pPlayers[idx];
		if (!pPlayer)
			continue;
		classstate_t &St = s_State[idx];
		entvars_t *pev = pPlayer->pev;
		float Max = pev->max_health > 0 ? pev->max_health : 100;
		float Heal = 0;
		int Class = ClassOf(pPlayer);
		if (Class >= 0 && g_MSClasses[Class].RegenPerSecond > 0 && gpGlobals->time - St.LastHurt >= g_MSClasses[Class].RegenDelay)
			Heal = g_MSClasses[Class].RegenPerSecond * CLASS_TICK;
		for (int o = 1; o <= gpGlobals->maxClients && o <= MAXPLAYERS; o++)
		{
			int Other = o != idx ? ClassOf(pPlayers[o]) : MSCLASS_NONE; // an aura heals the others only: health never comes back by itself
			if (Other < 0 || g_MSClasses[Other].AuraRadius <= 0 || (pPlayers[o]->pev->origin - pev->origin).Length() > g_MSClasses[Other].AuraRadius)
				continue;
			Heal = max(Heal, g_MSClasses[Other].AuraPerSecond * CLASS_TICK);
		}
		if (Heal > 0 && pev->health < Max)
			pev->health = min(Max, pev->health + Heal);
		St.LastHealth = pev->health;
	}
}

// Every frame, after the game's own frame has begun
void MSClassFx_Think()
{
	if (!MSHost_Adventure())
		return;
	bool DoTick = gpGlobals->time >= s_NextTick || s_NextTick > gpGlobals->time + CLASS_TICK;
	bool DoModel = gpGlobals->time >= s_NextModel || s_NextModel > gpGlobals->time + 1.0f;
	if (DoModel)
		s_NextModel = gpGlobals->time + 1.0f;
	if (gpGlobals->time >= s_NextCvar || s_NextCvar > gpGlobals->time + 2.0f)
	{
		// Said again every 2 s, as weaponrestriction is (equip.cpp): a map's config may set the server's after us
		s_NextCvar = gpGlobals->time + 2.0f;
		float Now = CVAR_GET_FLOAT("sv_maxspeed"), Ceiling = SpeedCeiling();
		if (Now < Ceiling - 0.5f)
		{
			if (s_OldMaxspeed < 0)
				s_OldMaxspeed = Now;
			CVAR_SET_FLOAT("sv_maxspeed", Ceiling);
		}
	}
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = ClassPlayer(idx);
		if (!pPlayer || FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
		{
			if (!pPlayer)
				memset(&s_State[idx], 0, sizeof(classstate_t));
			continue;
		}
		classstate_t &St = s_State[idx];
		bool Living = Alive(pPlayer);
		if (Living && !St.WasAlive)
		{
			FullHealth(pPlayer, St); // a new life: TS has just given it 100
			St.LastHurt = gpGlobals->time;
		}
		St.WasAlive = Living;
		if (Living)
		{
			if (pPlayer->pev->health < St.LastHealth - 0.01f)
				St.LastHurt = gpGlobals->time;
			St.LastHealth = pPlayer->pev->health;
			KeepSpeed(pPlayer, St);
		}
		if (DoModel)
			KeepModel(pPlayer, St);
	}
	if (DoTick)
	{
		s_NextTick = gpGlobals->time + CLASS_TICK;
		Tick();
	}
}

// A character has just been chosen, made or given a class (charwindow.cpp): its health, speed and look at once
void MSClassFx_Chosen(CBasePlayer *pPlayer)
{
	int idx = pPlayer->entindex();
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	classstate_t &St = s_State[idx];
	St.pLooked = NULL; // another character, another look
	MSEquip_FillKit(pPlayer); // a character made with an older kit: a gun for each slot
	if (Alive(pPlayer))
	{
		FullHealth(pPlayer, St);
		KeepSpeed(pPlayer, St);
	}
	if (!FBitSet(pPlayer->pev->flags, FL_FAKECLIENT))
		KeepModel(pPlayer, St);
}

// A new character's starting kit: each item given, then equipped into its slot or worn, as the inventory's "use"
void MSClassFx_GiveKit(CBasePlayer *pPlayer, int Class)
{
	MSEquip_GiveKit(pPlayer, Class);
}

// The worldspawn, after the map's mode is decided: the characters' models load with the map. One that does not is read from the disk by every
// player's game, skin and all, in the frame somebody who wears it is first seen
static void LoadLook(const char *pszModel)
{
	char szPath[64];
	if (!pszModel || !pszModel[0] || snprintf(szPath, sizeof(szPath), "models/player/%s/%s.mdl", pszModel, pszModel) >= (int)sizeof(szPath))
		return;
	int Size = 0;
	byte *pFile = LOAD_FILE_FOR_ME(szPath, &Size);
	if (!pFile)
		return;
	FREE_FILE(pFile);
	PRECACHE_MODEL((char *)STRING(ALLOC_STRING(szPath)));
}

void MSClassFx_MapStart()
{
	if (!MSHost_Adventure())
		return;
	for (int b = 0; b < MSCLASS_BASES; b++)
	{
		LoadLook(MSClass_PlainModel(GENDER_MALE, b));
		LoadLook(MSClass_PlainModel(GENDER_FEMALE, b));
	}
	if (!CVAR_GET_FLOAT("msscript_classes"))
		return;
	for (int c = 0; c < MSCLASSES; c++)
	{
		LoadLook(g_MSClasses[c].Bare);
		LoadLook(g_MSClasses[c].Armoured);
		for (int l = 0; l < MSCLASS_LOOKS && g_MSClasses[c].Looks[l].Look; l++)
			LoadLook(g_MSClasses[c].Looks[l].Model);
	}
}

void MSClassFx_Activate()
{
	memset(s_State, 0, sizeof(s_State));
	s_NextTick = s_NextModel = s_NextCvar = 0;
}

// The map's end: every model written goes back to the player's own (the next map may have no adventure), and the
// server's sv_maxspeed comes back
void MSClassFx_MapEnd()
{
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		classstate_t &St = s_State[idx];
		edict_t *pEdict = INDEXENT(idx);
		if (St.Forced[0] && St.Own[0] && pEdict && !pEdict->free && pEdict->pvPrivateData)
		{
			char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
			const char *pszLive = pInfo ? g_engfuncs.pfnInfoKeyValue(pInfo, "model") : "";
			if (pszLive && !stricmp(pszLive, St.Forced))
				g_engfuncs.pfnSetClientKeyValue(idx, pInfo, (char *)"model", St.Own);
		}
		memset(&St, 0, sizeof(St));
	}
	if (s_OldMaxspeed >= 0)
		CVAR_SET_FLOAT("sv_maxspeed", s_OldMaxspeed);
	s_OldMaxspeed = -1;
}

void MSClassFx_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx >= 1 && idx <= MAXPLAYERS)
		memset(&s_State[idx], 0, sizeof(classstate_t));
}
