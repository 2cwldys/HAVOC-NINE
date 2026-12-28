// msscript: the implant core on the server (design/implants.md, section 8 is the protocol). Ours. The rules are host-free in
// src/character/implants.cpp; this file is what they do in TS:
//  - the player's commands: ms_implant use 1|2 (the keys), ms_implant install <cell> and ms_implant remove <slot> (the inventory
//    window). Installing and removing need a doctor (MSImplant_Doctor) or msscript_implant_anywhere 1. Actives are refused on
//    roleplay maps unless msscript_implant_rp_actives 1. Refusals go to the event log;
//  - the neural load: each use adds the implant's load; an overload stuns (the move speed cut to a crawl: TS has no stun of its
//    own), takes MSIMP_OVERLOAD_DAMAGE of health past the shield (never the last point of it), and locks every active;
//  - the effects: an active's IMPLANT_EFFECT picks the function it calls (implants_fx.h; sandevistan.cpp, implants_basic.cpp),
//    a passive's is told when it is in place, when not, and four times a second;
//  - the HUD: the user message MSImp (SHOW, HIDE; FX for the effects' own files, MSImplant_SendFx) to a game that says
//    _msimp 1 or more in its userinfo, as MSAbil goes to _msabil: sent on a change and every 5 s otherwise. The inventory
//    window's part (MSInv's MSI_IMPLANTS and the installed mark) is invwindow.cpp's, from MSImplant_Layout;
//  - the console command msscript_implant, for tests.
#include "inc_weapondefs.h"
#include "logfile.h"
#include "Global.h"
#include "../character/inventory.h"
#include "../character/rolls.h"
#include "../character/implants.h"
#undef DLLEXPORT
#define DLLEXPORT __declspec(dllexport)
#include <meta_api.h>
#include "eventlog.h" // MSEventLog_Notice: the player's lines in the event log
#include "gearshare.h"
#include "implants_fx.h"
#include "msfx.h"
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

CBaseEntity *MSHost_Entity(int idx);
bool MSInvWindow_Ensure(CBasePlayer *pPlayer); // invwindow.cpp
void MSInvWindow_Implants(CBasePlayer *pPlayer);
void MSImplant_Doctor(CBasePlayer *pPlayer, bool On);

#define IMP_DOCTOR_REACH 160.0f // a doctor's install mode ends when the player walks this far from where it opened
#define IMP_CRAWL 0.15f			// an overload's stun: the move speed multiplied by this
#define IMP_TICK 0.25f			// passives are looked at this often
#define IMP_RESEND 5.0f			// seconds between MSImp sends when nothing changed
#define IMP_PROTOCOL 1			// _msimp at least this: the client reads MSImp and MSInv's implant parts

// MSImp's ops and flags (implants.md section 8; the client's implanthud reads them)
enum
{
	IMP_MSG_SHOW = 1,
	IMP_MSG_HIDE = 2,
	IMP_MSG_FX = 3,
};
enum
{
	IMP_LOAD_OVERLOAD = 1, // the actives are locked after an overload
	IMP_LOAD_HIGH = 2,	   // the load is above MSIMP_GLITCH
};
enum // as abilities.cpp's AB_FLAG_*
{
	IMP_FLAG_READY = 1,
	IMP_FLAG_ACTIVE = 2,
	IMP_FLAG_BLOCKED = 4,
};

// Read by name: Metamod registers a copy, so the struct's own value never leaves its default
static cvar_t s_Anywhere = {"msscript_implant_anywhere", "0", FCVAR_SERVER | FCVAR_UNLOGGED};
static cvar_t s_RpActives = {"msscript_implant_rp_actives", "0", FCVAR_SERVER | FCVAR_UNLOGGED};
static cvar_t s_GotCvar = {"msscript_implant_got", "", FCVAR_SERVER | FCVAR_UNLOGGED}; // the answer of msscript_implant_open

struct impstate_t
{
	void *pBound; // the stand-in this state is for: a new one (a player who joined) starts afresh
	bool Doctor;  // a doctor's install mode is open for him
	bool Clinic;  // his implant window is open (Apollo RP's ARP_NPCs): the doctor installs, the player himself cannot
	Vector DoctorAt;
	msimpload_t Load;
	float ReadyAt[MSIMP_SLOTS];		 // an active of the slot is ready again at
	float RunningUntil[MSIMP_SLOTS]; // its effect runs until
	const msitemkind_t *Passive[MSIMP_SLOTS]; // the passives in place, as last told to their effects
	unsigned PassiveRoll[MSIMP_SLOTS];
	bool Stunned; // the stun's start was said
	float NextTick;
	bool Shown; // the HUD shows the implants
	int SentSig;
	float NextSend;
};
static impstate_t s_St[MAXPLAYERS + 1];
static int s_MsgImp;
static bool s_Precached;
static const char *s_SndInstall = "items/suitchargeok1.wav";
static const char *s_SndOverload = "uncloak.wav";

//
// Players
//
static CBasePlayer *ImpPlayer(int idx)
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
static bool HasCharacter(CBasePlayer *pPlayer) { return pPlayer && pPlayer->m_Inventory.size() > 0; }
// The console's player: a slot number, #userid, or part of a name (one player only)
static CBasePlayer *FindPlayer(const char *psz)
{
	if (!psz || !*psz)
		return NULL;
	bool Digits = true;
	for (const char *p = psz; *p; p++)
		if (*p < '0' || *p > '9')
			Digits = false;
	if (Digits)
		return ImpPlayer(atoi(psz));
	CBasePlayer *pFound = NULL;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = ImpPlayer(idx);
		if (!pPlayer)
			continue;
		if (psz[0] == '#' && psz[1])
		{
			if (GETPLAYERUSERID(pPlayer->edict()) == atoi(psz + 1))
				return pPlayer;
			continue;
		}
		char Name[64], Want[64];
		strncpy(Name, STRING(pPlayer->pev->netname), sizeof(Name) - 1);
		strncpy(Want, psz, sizeof(Want) - 1);
		Name[sizeof(Name) - 1] = Want[sizeof(Want) - 1] = 0;
		for (char *p = Name; *p; p++)
			*p = (char)tolower((unsigned char)*p);
		for (char *p = Want; *p; p++)
			*p = (char)tolower((unsigned char)*p);
		if (!strstr(Name, Want))
			continue;
		if (pFound)
			return NULL; // more than one player has that in his name
		pFound = pPlayer;
	}
	return pFound;
}
static impstate_t *State(CBasePlayer *pPlayer)
{
	int idx = pPlayer ? pPlayer->entindex() : 0;
	if (idx < 1 || idx > MAXPLAYERS)
		return NULL;
	impstate_t &St = s_St[idx];
	if (St.pBound != (void *)pPlayer)
	{
		memset(&St, 0, sizeof(St));
		St.pBound = pPlayer;
		MSImpLoad_Reset(St.Load, gpGlobals->time);
	}
	return &St;
}
static void Say(CBasePlayer *pPlayer, const char *pszText, int Kind = MSLOG_UNABLE) { MSEventLog_Notice(pPlayer->edict(), Kind, pszText); }
static float Left(float Until) { return Until > gpGlobals->time ? Until - gpGlobals->time : 0; }
static int Tenths(float Seconds) { return (int)min(30000.0f, max(0.0f, Seconds * 10 + 0.5f)); }
static bool RoleplayMap() { return MSHost_Mode() == MSMODE_RP || MSHost_RoleplayMapName(STRING(gpGlobals->mapname)); }

// The cell's kind when it holds an implant, else NULL
static const msitemkind_t *ImplantOf(CBasePlayer *pPlayer, int Cell)
{
	if (Cell < 0 || Cell >= (int)pPlayer->m_Inventory.size() || pPlayer->m_Inventory[Cell].Count < 1)
		return NULL;
	const msitemkind_t *pKind = MSItem_Kind(pPlayer->m_Inventory[Cell].Kind);
	return pKind && pKind->Type == MSITEM_IMPLANT && pKind->ImplantSlot >= 0 && pKind->ImplantSlot < MSIMP_SLOTS ? pKind : NULL;
}
int MSImplant_Installed(CBasePlayer *pPlayer, int Slot)
{
	for (int i = 0; pPlayer && i < (int)pPlayer->m_Inventory.size(); i++)
	{
		const msitemkind_t *pKind = ImplantOf(pPlayer, i);
		if (pKind && pKind->ImplantSlot == Slot && (pPlayer->m_Inventory[i].State & MSSTATE_INSTALLED))
			return i;
	}
	return -1;
}
static int Used(CBasePlayer *pPlayer)
{
	int Total = 0;
	for (int s = 0; s < MSIMP_SLOTS; s++)
	{
		int Cell = MSImplant_Installed(pPlayer, s);
		if (Cell >= 0)
			Total += MSImplant_Cost(ImplantOf(pPlayer, Cell), pPlayer->m_Inventory[Cell].Roll);
	}
	return Total;
}
static int Capacity(CBasePlayer *pPlayer) { return MSImplant_Capacity(pPlayer->SkillAvg()); }
static msstring CellName(CBasePlayer *pPlayer, int Cell) { return MSRoll_Name(ImplantOf(pPlayer, Cell), pPlayer->m_Inventory[Cell].Roll); }

// The installed actives in slot order: their slots, up to MSIMP_ACTIVES
static int Actives(CBasePlayer *pPlayer, int Slots[MSIMP_ACTIVES])
{
	int n = 0;
	for (int s = 0; s < MSIMP_SLOTS && n < MSIMP_ACTIVES; s++)
	{
		int Cell = MSImplant_Installed(pPlayer, s);
		if (Cell >= 0 && ImplantOf(pPlayer, Cell)->ImplantActive)
			Slots[n++] = s;
	}
	return n;
}

// The installed bit of a cell: Apollo RP's item turns into the one with that state (MSGear_Turn) when the character's items are
// its own; else the cell changes in place. False: nothing changed
static bool SetInstalled(CBasePlayer *pPlayer, int Cell, bool On)
{
	unsigned State = pPlayer->m_Inventory[Cell].State, Now = On ? (State | MSSTATE_INSTALLED) : (State & ~(unsigned)MSSTATE_INSTALLED);
	if (Now == State)
		return true;
	if (pPlayer->m_GearLinked)
		return MSGear_Turn(pPlayer, Cell, Now);
	pPlayer->m_Inventory[Cell].State = Now;
	return true;
}

//
// What the effects are offered (implants_fx.h)
//
void MSImplant_SendFx(CBasePlayer *pPlayer, int Effect, bool On, int Rate, float Seconds);
bool MSImplant_Stunned(CBasePlayer *pPlayer)
{
	impstate_t *St = State(pPlayer);
	return St && MSImpLoad_Stunned(St->Load, gpGlobals->time);
}
// A passive's trigger spends neural load (IN3: Kerenzikov, the reflex tuner): true when it overloaded. Locked: the actives are locked
// after an overload, and a trigger waits too
static void Overloaded(CBasePlayer *pPlayer, impstate_t &St);
bool MSImplant_AddLoad(CBasePlayer *pPlayer, float Amount)
{
	impstate_t *St = State(pPlayer);
	if (!St || Amount <= 0 || !Alive(pPlayer))
		return false;
	if (!MSImpLoad_Add(St->Load, Amount, gpGlobals->time))
		return false;
	Overloaded(pPlayer, *St);
	return true;
}
bool MSImplant_Locked(CBasePlayer *pPlayer)
{
	impstate_t *St = State(pPlayer);
	return St && MSImpLoad_Locked(St->Load, gpGlobals->time);
}
void MSImplant_EffectEnded(CBasePlayer *pPlayer, const char *pszEffect)
{
	impstate_t *St = State(pPlayer);
	for (int s = 0; St && pszEffect && s < MSIMP_SLOTS; s++)
	{
		int Cell = MSImplant_Installed(pPlayer, s);
		if (Cell >= 0 && !stricmp(const_cast<msitemkind_t *>(ImplantOf(pPlayer, Cell))->ImplantEffect.c_str(), pszEffect))
			St->RunningUntil[s] = 0, St->NextSend = 0;
	}
}

// The move speed is multiplied by this (classplay.cpp's KeepSpeed): an overload's stun, and the passives' parts
float MSImplant_SpeedScale(CBasePlayer *pPlayer)
{
	if (!HasCharacter(pPlayer) || !MSHost_Adventure())
		return 1.0f;
	impstate_t *St = State(pPlayer);
	float Scale = St && MSImpLoad_Stunned(St->Load, gpGlobals->time) ? IMP_CRAWL : 1.0f;
	for (int s = 0; St && s < MSIMP_SLOTS; s++)
		if (St->Passive[s])
			Scale *= MSImplant_PassiveSpeed(pPlayer, St->Passive[s], St->PassiveRoll[s]);
	return Scale;
}

//
// The doctor
//
// For invwindow.cpp: MSInv's MSI_IMPLANTS. The installed cell of each slot (-1 empty), the capacity and what is used; true when a
// doctor's install mode is open
bool MSImplant_Layout(CBasePlayer *pPlayer, int Cells[MSIMP_SLOTS], int &Cap, int &Use)
{
	for (int s = 0; s < MSIMP_SLOTS; s++)
		Cells[s] = HasCharacter(pPlayer) ? MSImplant_Installed(pPlayer, s) : -1;
	Cap = HasCharacter(pPlayer) ? Capacity(pPlayer) : 0;
	Use = HasCharacter(pPlayer) ? Used(pPlayer) : 0;
	impstate_t *St = State(pPlayer);
	return St && St->Doctor;
}
// A doctor (Apollo RP's Cloning Officer, a field doctor) opens or closes his install mode for the player. Closing his window,
// walking away (past IMP_DOCTOR_REACH) or dying closes it too
void MSImplant_Doctor(CBasePlayer *pPlayer, bool On)
{
	impstate_t *St = State(pPlayer);
	if (!St || St->Doctor == On)
		return;
	St->Doctor = On;
	St->DoctorAt = pPlayer->pev->origin;
	if (On && !pPlayer->m_GearLinked)
		MSInvWindow_Ensure(pPlayer); // our window, open beside him (Apollo RP's own window opens its own way)
	if (On)
		Say(pPlayer, "The doctor can install and remove your implants now. Drag one onto its slot.", MSLOG_BLUE);
	MSInvWindow_Implants(pPlayer);
}
static bool MayInstall(CBasePlayer *pPlayer, msstring &Why)
{
	impstate_t *St = State(pPlayer);
	if (CVAR_GET_FLOAT(s_Anywhere.name) != 0 || (St && St->Doctor))
		return true;
	Why = "Only a doctor can install or remove implants.";
	return false;
}

//
// Installing and removing
//
static bool Remove(CBasePlayer *pPlayer, int Slot, msstring &Why, bool Tell)
{
	int Cell = MSImplant_Installed(pPlayer, Slot);
	if (Cell < 0)
	{
		Why = "Nothing is installed there.";
		return false;
	}
	msstring Name = CellName(pPlayer, Cell);
	if (!SetInstalled(pPlayer, Cell, false))
	{
		Why = "That cannot be removed now.";
		return false;
	}
	if (Tell)
		Say(pPlayer, UTIL_VarArgs("%s removed. It is back in your inventory.", Name.c_str()), MSLOG_NORMAL);
	return true;
}
bool MSImplant_Install(CBasePlayer *pPlayer, int Cell, msstring &Why)
{
	if (!HasCharacter(pPlayer))
	{
		Why = "Choose a character first.";
		return false;
	}
	if (!MayInstall(pPlayer, Why))
		return false;
	const msitemkind_t *pKind = ImplantOf(pPlayer, Cell);
	if (!pKind)
	{
		Why = "That is not an implant.";
		return false;
	}
	if (pPlayer->m_Inventory[Cell].State & MSSTATE_INSTALLED)
	{
		Why = "That is installed already.";
		return false;
	}
	if (!Alive(pPlayer))
	{
		Why = "Not while dead.";
		return false;
	}
	int Slot = pKind->ImplantSlot, Old = MSImplant_Installed(pPlayer, Slot);
	int Cost = MSImplant_Cost(pKind, pPlayer->m_Inventory[Cell].Roll);
	int Free = Capacity(pPlayer) - Used(pPlayer) + (Old >= 0 ? MSImplant_Cost(ImplantOf(pPlayer, Old), pPlayer->m_Inventory[Old].Roll) : 0);
	if (Cost > Free)
	{
		Why = UTIL_VarArgs("That takes %d capacity and you have %d free.", Cost, max(0, Free));
		return false;
	}
	msstring OldName = Old >= 0 ? CellName(pPlayer, Old) : msstring("");
	if (Old >= 0 && !Remove(pPlayer, Slot, Why, false)) // one a slot: the old one goes back to the cells first
		return false;
	msstring Name = CellName(pPlayer, Cell);
	if (!SetInstalled(pPlayer, Cell, true))
	{
		Why = "That cannot be installed now.";
		return false;
	}
	if (OldName.len())
		Say(pPlayer, UTIL_VarArgs("%s installed in your %s. %s is back in your inventory.", Name.c_str(), MSImplant_SlotName(Slot), OldName.c_str()), MSLOG_GOOD);
	else
		Say(pPlayer, UTIL_VarArgs("%s installed in your %s.", Name.c_str(), MSImplant_SlotName(Slot)), MSLOG_GOOD);
	if (s_Precached)
		EMIT_SOUND_DYN2(pPlayer->edict(), CHAN_ITEM, s_SndInstall, 0.8f, ATTN_NORM, 0, PITCH_NORM);
	ALERT(at_console, "msscript: %s installed %s in %s\n", STRING(pPlayer->pev->netname), Name.c_str(), MSImplant_SlotId(Slot));
	return true;
}
bool MSImplant_RemoveSlot(CBasePlayer *pPlayer, int Slot, msstring &Why)
{
	if (!HasCharacter(pPlayer) || !MayInstall(pPlayer, Why))
		return false;
	if (Slot < 0 || Slot >= MSIMP_SLOTS)
	{
		Why = "There is no such slot.";
		return false;
	}
	return Remove(pPlayer, Slot, Why, true);
}

//
// The overload
//
static void Overloaded(CBasePlayer *pPlayer, impstate_t &St)
{
	// health past the shield: never the last point of it (an overload hurts and stuns, it does not kill)
	entvars_t *pev = pPlayer->pev;
	pev->health = max(1.0f, pev->health - MSIMP_OVERLOAD_DAMAGE);
	MSFx_Tint(pPlayer->entindex(), Vector(255, 40, 40), 110, 0.8f, 255);
	if (s_Precached)
		EMIT_SOUND_DYN2(pPlayer->edict(), CHAN_BODY, s_SndOverload, 1.0f, ATTN_NORM, 0, 70);
	Say(pPlayer, UTIL_VarArgs("Neural overload. Your implants are locked for %.0f s.", MSIMP_LOCK), MSLOG_ATTACKED);
	St.Stunned = true;
	St.NextSend = 0;
	ALERT(at_console, "msscript: %s overloaded\n", STRING(pev->netname));
}

//
// Using an active
//
static bool Use(CBasePlayer *pPlayer, int Which, msstring &Why)
{
	impstate_t *St = State(pPlayer);
	if (!St || !HasCharacter(pPlayer))
	{
		Why = "Choose a character first.";
		return false;
	}
	if (!Alive(pPlayer))
	{
		Why = "Not while dead.";
		return false;
	}
	if (RoleplayMap() && CVAR_GET_FLOAT(s_RpActives.name) == 0)
	{
		Why = "Active implants are off in the city.";
		return false;
	}
	int Slots[MSIMP_ACTIVES], n = Actives(pPlayer, Slots);
	if (Which < 1 || Which > n)
	{
		Why = n ? "You have no implant for that key." : "You have no active implant installed.";
		return false;
	}
	float Now = gpGlobals->time;
	if (MSImpLoad_Locked(St->Load, Now))
	{
		Why = UTIL_VarArgs("Your implants are locked for %d s after the overload.", (int)ceil(Left(St->Load.LockedUntil)));
		return false;
	}
	if (Used(pPlayer) > Capacity(pPlayer))
	{
		Why = "Your implants take more capacity than you have. Active ones stay off until they fit.";
		return false;
	}
	int Slot = Slots[Which - 1], Cell = MSImplant_Installed(pPlayer, Slot);
	const msitemkind_t *pKind = ImplantOf(pPlayer, Cell);
	unsigned Roll = pPlayer->m_Inventory[Cell].Roll;
	msstring Name = CellName(pPlayer, Cell);
	if (Now < St->ReadyAt[Slot])
	{
		Why = UTIL_VarArgs("%s is ready in %d s.", Name.c_str(), (int)ceil(Left(St->ReadyAt[Slot])));
		return false;
	}
	const char *pszEffect = const_cast<msitemkind_t *>(pKind)->ImplantEffect.c_str();
	bool Done;
	if (!stricmp(pszEffect, "sandevistan"))
		Done = MSSandevistan_Use(pPlayer, pKind, Roll, Why);
	else if (!stricmp(pszEffect, "scanner"))
		Done = MSScanner_Use(pPlayer, pKind, Roll, Why);
	else
	{
		Why = UTIL_VarArgs("%s does nothing yet.", Name.c_str());
		Done = false;
	}
	if (!Done)
	{
		if (!Why.len())
			Why = "Not now.";
		return false;
	}
	St->ReadyAt[Slot] = Now + pKind->ImplantCooldown;
	St->RunningUntil[Slot] = Now + MSImplant_Duration(pKind, Roll);
	St->NextSend = 0;
	if (MSImpLoad_Add(St->Load, MSImplant_Load(pKind, Roll), Now))
		Overloaded(pPlayer, *St);
	ALERT(at_console, "msscript: %s used %s, load %.0f\n", STRING(pPlayer->pev->netname), Name.c_str(), St->Load.Load);
	return true;
}

// "ms_implant use 1|2", "ms_implant install <cell>", "ms_implant remove <slot>"
bool MSImplant_Command(edict_t *pEdict)
{
	if (stricmp(CMD_ARGV(0), "ms_implant"))
		return false;
	CBasePlayer *pPlayer = ImpPlayer(ENTINDEX(pEdict));
	if (!pPlayer)
		return true;
	if (!MSHost_Adventure())
	{
		Say(pPlayer, "Implants work on adventure and roleplay maps.");
		return true;
	}
	const char *pszOp = CMD_ARGV(1);
	msstring Why;
	if (!stricmp(pszOp, "use") && CMD_ARGC() >= 3)
		Use(pPlayer, atoi(CMD_ARGV(2)), Why);
	else if (!stricmp(pszOp, "install") && CMD_ARGC() >= 3)
	{
		if (MSImplant_Install(pPlayer, atoi(CMD_ARGV(2)), Why))
			MSInvWindow_Implants(pPlayer);
	}
	else if (!stricmp(pszOp, "remove") && CMD_ARGC() >= 3)
	{
		const char *pszSlot = CMD_ARGV(2);
		int Slot = isdigit((unsigned char)pszSlot[0]) ? atoi(pszSlot) : MSImplant_SlotById(pszSlot);
		if (MSImplant_RemoveSlot(pPlayer, Slot, Why))
			MSInvWindow_Implants(pPlayer);
	}
	else
		Why = "Use ms_implant use 1, ms_implant use 2, ms_implant install <cell> or ms_implant remove <slot>.";
	if (Why.len())
		Say(pPlayer, Why);
	impstate_t *St = State(pPlayer);
	if (St)
		St->NextSend = 0;
	return true;
}

//
// The HUD
//
static bool Reads(edict_t *pEdict)
{
	if (s_MsgImp <= 0 || !pEdict || FBitSet(pEdict->v.flags, FL_FAKECLIENT))
		return false;
	char *pInfo = g_engfuncs.pfnGetInfoKeyBuffer(pEdict);
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msimp") : "";
	return psz && atoi(psz) >= IMP_PROTOCOL;
}
// For invwindow.cpp: the client reads MSInv's implant parts too
bool MSImplant_Clinic(CBasePlayer *pPlayer)
{
	impstate_t *St = State(pPlayer);
	return St && St->Clinic;
}
// ... and its MSI_FITS: what the implant in a cell fits and takes; false: there is none
bool MSImplant_Fit(CBasePlayer *pPlayer, int Cell, int &Slot, int &Cost)
{
	const msitemkind_t *pKind = HasCharacter(pPlayer) ? ImplantOf(pPlayer, Cell) : NULL;
	if (!pKind)
		return false;
	Slot = pKind->ImplantSlot;
	Cost = MSImplant_Cost(pKind, pPlayer->m_Inventory[Cell].Roll);
	return true;
}
bool MSImplant_ClientReads(edict_t *pEdict)
{
	char *pInfo = pEdict ? g_engfuncs.pfnGetInfoKeyBuffer(pEdict) : NULL;
	const char *psz = pInfo ? H9UInfo_Get(pInfo, "_msimp") : "";
	return pEdict && !FBitSet(pEdict->v.flags, FL_FAKECLIENT) && psz && atoi(psz) >= IMP_PROTOCOL;
}
void MSImplant_SendFx(CBasePlayer *pPlayer, int Effect, bool On, int Rate, float Seconds)
{
	if (!pPlayer || !Reads(pPlayer->edict()))
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgImp, NULL, pPlayer->edict());
	WRITE_BYTE(IMP_MSG_FX);
	WRITE_BYTE(Effect);
	WRITE_BYTE(On ? 1 : 0);
	WRITE_BYTE(max(0, min(Rate, 255)));
	WRITE_SHORT(Tenths(Seconds));
	MESSAGE_END();
}
static void Hud(CBasePlayer *pPlayer, impstate_t &St)
{
	edict_t *pEdict = pPlayer->edict();
	if (!Reads(pEdict))
		return;
	bool Any = false;
	for (int s = 0; s < MSIMP_SLOTS && HasCharacter(pPlayer) && !Any; s++)
		Any = MSImplant_Installed(pPlayer, s) >= 0;
	if (!Any)
	{
		if (St.Shown)
		{
			MESSAGE_BEGIN(MSG_ONE, s_MsgImp, NULL, pEdict);
			WRITE_BYTE(IMP_MSG_HIDE);
			MESSAGE_END();
			St.Shown = false;
		}
		return;
	}
	float Now = gpGlobals->time;
	MSImpLoad_Step(St.Load, Now);
	int Load = (int)(St.Load.Load + 0.5f);
	int LoadFlags = (MSImpLoad_Locked(St.Load, Now) ? IMP_LOAD_OVERLOAD : 0) | (St.Load.Load > MSIMP_GLITCH ? IMP_LOAD_HIGH : 0);
	bool Blocked = !Alive(pPlayer) || MSImpLoad_Locked(St.Load, Now) || Used(pPlayer) > Capacity(pPlayer) || (RoleplayMap() && CVAR_GET_FLOAT(s_RpActives.name) == 0);
	int Slots[MSIMP_ACTIVES], n = Actives(pPlayer, Slots);
	int Flags[MSIMP_ACTIVES];
	// what changes the picture beyond the client's own clock: the load by steps of 4, the flags, a cooldown or effect begun
	int Sig = Load / 4 * 7 + LoadFlags * 1009 + (int)(St.Load.LockedUntil * 10) + n * 31;
	for (int a = 0; a < n; a++)
	{
		int s = Slots[a];
		Flags[a] = (Now >= St.ReadyAt[s] && !Blocked ? IMP_FLAG_READY : 0) | (Now < St.RunningUntil[s] ? IMP_FLAG_ACTIVE : 0) | (Blocked ? IMP_FLAG_BLOCKED : 0);
		Sig = Sig * 31 + s * 3 + Flags[a] * 101 + (int)(St.ReadyAt[s] * 10) + (int)(St.RunningUntil[s] * 10) * 7 + MSImplant_Installed(pPlayer, s) * 13;
	}
	if (St.Shown && Sig == St.SentSig && Now < St.NextSend)
		return;
	MESSAGE_BEGIN(MSG_ONE, s_MsgImp, NULL, pEdict);
	WRITE_BYTE(IMP_MSG_SHOW);
	WRITE_BYTE(max(0, min(Load, 100)));
	WRITE_BYTE(LoadFlags);
	WRITE_SHORT(Tenths(Left(St.Load.LockedUntil)));
	WRITE_BYTE(n);
	for (int a = 0; a < n; a++)
	{
		int s = Slots[a], Cell = MSImplant_Installed(pPlayer, s);
		const msitemkind_t *pKind = ImplantOf(pPlayer, Cell);
		char Name[16]; // short, for the meter: the kind's own name, not the tier's
		_snprintf(Name, sizeof(Name) - 1, "%s", const_cast<msitemkind_t *>(pKind)->Name.c_str());
		Name[sizeof(Name) - 1] = 0;
		for (char *p = Name; *p; p++)
			if (*p == '%' || *p == '^')
				*p = ' ';
		WRITE_BYTE(s);
		WRITE_STRING(Name);
		WRITE_BYTE(Flags[a]);
		WRITE_SHORT(Tenths(Left(St.ReadyAt[s])));
		WRITE_SHORT(Tenths(pKind->ImplantCooldown));
		WRITE_SHORT(Tenths(Left(St.RunningUntil[s])));
	}
	MESSAGE_END();
	St.Shown = true;
	St.SentSig = Sig;
	St.NextSend = Now + IMP_RESEND;
}

//
// The passives
//
static void PassivesOff(CBasePlayer *pPlayer, impstate_t &St)
{
	for (int s = 0; s < MSIMP_SLOTS; s++)
		if (St.Passive[s])
		{
			const msitemkind_t *pKind = St.Passive[s];
			St.Passive[s] = NULL;
			if (pPlayer)
				MSImplant_Passive(pPlayer, pKind, St.PassiveRoll[s], MSIMP_PASSIVE_OFF);
		}
}
static void Passives(CBasePlayer *pPlayer, impstate_t &St)
{
	for (int s = 0; s < MSIMP_SLOTS; s++)
	{
		int Cell = HasCharacter(pPlayer) ? MSImplant_Installed(pPlayer, s) : -1;
		const msitemkind_t *pKind = Cell >= 0 ? ImplantOf(pPlayer, Cell) : NULL;
		if (pKind && pKind->ImplantActive)
			pKind = NULL;
		unsigned Roll = pKind ? pPlayer->m_Inventory[Cell].Roll : 0;
		if (St.Passive[s] && (St.Passive[s] != pKind || St.PassiveRoll[s] != Roll))
		{
			const msitemkind_t *pWas = St.Passive[s];
			St.Passive[s] = NULL;
			MSImplant_Passive(pPlayer, pWas, St.PassiveRoll[s], MSIMP_PASSIVE_OFF);
		}
		if (pKind && !St.Passive[s])
		{
			St.Passive[s] = pKind;
			St.PassiveRoll[s] = Roll;
			MSImplant_Passive(pPlayer, pKind, Roll, MSIMP_PASSIVE_ON);
		}
		if (St.Passive[s])
			MSImplant_Passive(pPlayer, St.Passive[s], St.PassiveRoll[s], MSIMP_PASSIVE_TICK);
	}
}

//
// The plugin's calls (plugin.cpp)
//
void MSImplant_MapStart()
{
	s_MsgImp = REG_USER_MSG("MSImp", -1);
	memset(s_St, 0, sizeof(s_St));
	s_Precached = false;
	if (!MSHost_Adventure())
		return;
	PRECACHE_SOUND((char *)s_SndInstall);
	PRECACHE_SOUND((char *)s_SndOverload);
	s_Precached = true;
}
void MSImplant_Think()
{
	if (!MSHost_Adventure())
		return;
	float Now = gpGlobals->time;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = ImpPlayer(idx);
		if (!pPlayer)
		{
			if (s_St[idx].pBound)
				PassivesOff(NULL, s_St[idx]);
			memset(&s_St[idx], 0, sizeof(impstate_t));
			continue;
		}
		impstate_t *St = State(pPlayer);
		if (!St)
			continue;
		bool Living = Alive(pPlayer);
		if (!Living)
		{
			for (int s = 0; s < MSIMP_SLOTS; s++)
				St->RunningUntil[s] = 0; // a death ends what was running
			St->Load.StunUntil = 0;
		}
		// the doctor's install mode ends with a death or a walk away; his implant window is closed by ARP_NPCs, whose it is
		if (St->Clinic && (!Living || (pPlayer->pev->origin - St->DoctorAt).Length() > IMP_DOCTOR_REACH))
			St->Clinic = false;
		if (St->Doctor && (!Living || (pPlayer->pev->origin - St->DoctorAt).Length() > IMP_DOCTOR_REACH))
		{
			MSImplant_Doctor(pPlayer, false);
			if (Living)
				Say(pPlayer, "You walked away from the doctor.", MSLOG_NORMAL);
		}
		if (St->Stunned && !MSImpLoad_Stunned(St->Load, Now))
			St->Stunned = false;
		if (Now >= St->NextTick || St->NextTick > Now + IMP_TICK)
		{
			St->NextTick = Now + IMP_TICK;
			Passives(pPlayer, *St);
		}
		Hud(pPlayer, *St);
	}
}
void MSImplant_MapEnd()
{
	for (int idx = 1; idx <= MAXPLAYERS; idx++)
		if (s_St[idx].pBound)
			PassivesOff(idx <= gpGlobals->maxClients ? ImpPlayer(idx) : NULL, s_St[idx]);
	memset(s_St, 0, sizeof(s_St));
}
void MSImplant_Left(edict_t *pEdict)
{
	int idx = ENTINDEX(pEdict);
	if (idx < 1 || idx > MAXPLAYERS)
		return;
	if (s_St[idx].pBound)
		PassivesOff(ImpPlayer(idx), s_St[idx]);
	memset(&s_St[idx], 0, sizeof(impstate_t));
}

//
// msscript_implant status|test|give|install <player> <script> [tier]|doctor <player> <0|1>|load <player> <n>
//
static void SelfCheck(bool Ok, const char *pszWhat)
{
	SERVER_PRINT(UTIL_VarArgs("%s %s\n", Ok ? "PASS" : "FAIL", pszWhat));
}
static int s_TestPass, s_TestFail;
static void CountCheck(bool Ok, const char *pszWhat)
{
	(Ok ? s_TestPass : s_TestFail)++;
	SelfCheck(Ok, pszWhat);
}
static void Status()
{
	int Shown = 0;
	for (int idx = 1; idx <= gpGlobals->maxClients && idx <= MAXPLAYERS; idx++)
	{
		CBasePlayer *pPlayer = ImpPlayer(idx);
		if (!HasCharacter(pPlayer))
			continue;
		impstate_t *St = State(pPlayer);
		MSImpLoad_Step(St->Load, gpGlobals->time);
		SERVER_PRINT(UTIL_VarArgs("#%d %s: capacity %d of %d, load %.0f%s%s, overloads %d, doctor %d, _msimp %d\n", idx, STRING(pPlayer->pev->netname), Used(pPlayer),
			Capacity(pPlayer), St->Load.Load, MSImpLoad_Locked(St->Load, gpGlobals->time) ? " (locked)" : "", MSImpLoad_Stunned(St->Load, gpGlobals->time) ? " (stunned)" : "",
			St->Load.Overloads, St->Doctor ? 1 : 0, MSImplant_ClientReads(pPlayer->edict()) ? 1 : 0));
		for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		{
			const msitemkind_t *pKind = ImplantOf(pPlayer, i);
			if (!pKind)
				continue;
			bool In = (pPlayer->m_Inventory[i].State & MSSTATE_INSTALLED) != 0;
			int s = pKind->ImplantSlot;
			char Kind[128] = "passive"; // UTIL_VarArgs has one buffer: no call of it inside another
			if (pKind->ImplantActive)
				_snprintf(Kind, sizeof(Kind) - 1, "active %s, load %.1f, ready in %.1f s, running %.1f s", const_cast<msitemkind_t *>(pKind)->ImplantEffect.c_str(),
					MSImplant_Load(pKind, pPlayer->m_Inventory[i].Roll), Left(St->ReadyAt[s]), Left(St->RunningUntil[s]));
			Kind[sizeof(Kind) - 1] = 0;
			msstring Name = MSRoll_Name(pKind, pPlayer->m_Inventory[i].Roll);
			SERVER_PRINT(UTIL_VarArgs("   cell %d: %s (%s) %s %s, cost %d, %s%s\n", i, Name.c_str(), pPlayer->m_Inventory[i].Kind.c_str(),
				In ? "installed in" : "for", MSImplant_SlotId(s), MSImplant_Cost(pKind, pPlayer->m_Inventory[i].Roll), Kind,
				St->Passive[s] == pKind && In ? ", in place" : ""));
		}
		Shown++;
	}
	SERVER_PRINT(UTIL_VarArgs("msscript: implants on %s (mode %s), anywhere %g, rp actives %g, %d players with a character\n", STRING(gpGlobals->mapname), MSHost_ModeName(),
		CVAR_GET_FLOAT(s_Anywhere.name), CVAR_GET_FLOAT(s_RpActives.name), Shown));
}
static void Cmd_Implant()
{
	msstring What = CMD_ARGC() >= 2 ? CMD_ARGV(1) : "status";
	if (!stricmp(What.c_str(), "status"))
	{
		Status();
		return;
	}
	if (!stricmp(What.c_str(), "test"))
	{
		s_TestPass = s_TestFail = 0;
		MSImplant_SelfTest(CountCheck);
		SERVER_PRINT(UTIL_VarArgs("msscript: implants test, %d of %d pass\n", s_TestPass, s_TestPass + s_TestFail));
		return;
	}
	CBasePlayer *pPlayer = CMD_ARGC() >= 3 ? FindPlayer(CMD_ARGV(2)) : NULL;
	impstate_t *St = pPlayer ? State(pPlayer) : NULL;
	if (!St || !HasCharacter(pPlayer))
	{
		SERVER_PRINT("usage: msscript_implant status|test|give|install <player> <script> [tier 0-4]|doctor <player> <0|1>|load <player> <n> (player: a slot, #userid or part of a name; a player with a character)\n");
		return;
	}
	if ((!stricmp(What.c_str(), "give") || !stricmp(What.c_str(), "install")) && CMD_ARGC() >= 4)
	{
		bool AndInstall = !stricmp(What.c_str(), "install");
		msstring Script = CMD_ARGV(3);
		const msitemkind_t *pKind = MSItem_Kind(Script.c_str());
		if (!pKind || pKind->Type != MSITEM_IMPLANT)
		{
			SERVER_PRINT(UTIL_VarArgs("msscript: items/%s is no implant\n", Script.c_str()));
			return;
		}
		int Tier = CMD_ARGC() >= 5 ? atoi(CMD_ARGV(4)) : -1;
		unsigned Roll = MSRoll_Rollable(pKind) ? MSRoll_New(pKind, MSRoll_Power(pPlayer), Tier) : 0;
		int Cell = MSInv_GiveRolled(pPlayer, Script.c_str(), Roll, 0);
		SERVER_PRINT(Cell >= 0 ? UTIL_VarArgs("msscript: %s gets %s in cell %d\n", STRING(pPlayer->pev->netname), MSRoll_Name(pKind, Roll).c_str(), Cell) : "msscript: no room for it\n");
		if (AndInstall && Cell >= 0)
		{
			// a test's shortcut: installed at once, as with a doctor's window open for this one install
			bool WasDoctor = St->Doctor;
			St->Doctor = true;
			msstring Why;
			bool Done = MSImplant_Install(pPlayer, Cell, Why);
			St->Doctor = WasDoctor;
			if (Done)
				MSInvWindow_Implants(pPlayer);
			SERVER_PRINT(Done ? "msscript: installed\n" : UTIL_VarArgs("msscript: not installed: %s\n", Why.c_str()));
		}
	}
	else if (!stricmp(What.c_str(), "doctor") && CMD_ARGC() >= 4)
	{
		MSImplant_Doctor(pPlayer, atoi(CMD_ARGV(3)) != 0);
		SERVER_PRINT(UTIL_VarArgs("msscript: %s's doctor %s\n", STRING(pPlayer->pev->netname), St->Doctor ? "open" : "closed"));
	}
	else if (!stricmp(What.c_str(), "load") && CMD_ARGC() >= 4)
	{
		float n = (float)atof(CMD_ARGV(3));
		MSImpLoad_Step(St->Load, gpGlobals->time);
		if (n >= 100)
		{
			MSImpLoad_Overload(St->Load, gpGlobals->time);
			Overloaded(pPlayer, *St);
		}
		else
		{
			St->Load.Load = max(0.0f, n);
			St->Load.LastUse = gpGlobals->time;
		}
		St->NextSend = 0;
		SERVER_PRINT(UTIL_VarArgs("msscript: %s's load %.0f\n", STRING(pPlayer->pev->netname), St->Load.Load));
	}
	else
		SERVER_PRINT("usage: msscript_implant status|test|give|install <player> <script> [tier 0-4]|doctor <player> <0|1>|load <player> <n>\n");
}
static bool HasImplants(CBasePlayer *pPlayer)
{
	int Slot, Cost;
	for (int i = 0; i < (int)pPlayer->m_Inventory.size(); i++)
		if (MSImplant_Fit(pPlayer, i, Slot, Cost))
			return true;
	return false;
}
// "msscript_implant_open P" (ARP_NPCs, the Cloning Officer's "Implants" entry): the install mode opens for the player. The answer is in
// msscript_implant_got: "0" it has just opened (the visit is paid), "2" it was open already (nothing to pay), "1 text" it cannot be opened: he
// has no implant, for one.
// "msscript_implant_open P clinic": his game has the doctor's implant window. "3": his implants are told to it (MSInv IMPLANTS and FITS) and
// nothing is to be paid yet. Each install is asked for with msscript_implant_clinic
static void Cmd_Open()
{
	CBasePlayer *pPlayer = CMD_ARGC() >= 2 ? ImpPlayer(atoi(CMD_ARGV(1))) : NULL;
	impstate_t *St = pPlayer ? State(pPlayer) : NULL;
	const char *pszAnswer = "1 You cannot have implants installed now.";
	if (St && HasCharacter(pPlayer) && Alive(pPlayer))
	{
		if (!HasImplants(pPlayer))
			pszAnswer = "1 You have no implants. Find one first, then I can install it.";
		else if (CMD_ARGC() >= 3 && !stricmp(CMD_ARGV(2), "clinic"))
		{
			if (St->Doctor)
				MSImplant_Doctor(pPlayer, false);
			St->Clinic = true;
			St->DoctorAt = pPlayer->pev->origin;
			MSInvWindow_Implants(pPlayer);
			pszAnswer = "3";
		}
		else if (St->Doctor)
			pszAnswer = "2";
		else
		{
			MSImplant_Doctor(pPlayer, true);
			if (St->Doctor)
				pszAnswer = "0";
		}
	}
	CVAR_SET_STRING("msscript_implant_got", pszAnswer);
}
// "msscript_implant_clinic P install <cell> <slot> <cost>", "... P remove <slot> <cell>", "... P close": the doctor's own hand, for ARP_NPCs. The implant in the
// cell has to be the one the player saw: the same slot and cost. The answer is in msscript_implant_got: "0 text" done, "1 text" not, and why
static void Cmd_Clinic()
{
	CBasePlayer *pPlayer = CMD_ARGC() >= 3 ? ImpPlayer(atoi(CMD_ARGV(1))) : NULL;
	impstate_t *St = pPlayer ? State(pPlayer) : NULL;
	msstring What = CMD_ARGC() >= 3 ? CMD_ARGV(2) : "", Why, Done;
	int A = CMD_ARGC() >= 4 ? atoi(CMD_ARGV(3)) : -1, B = CMD_ARGC() >= 5 ? atoi(CMD_ARGV(4)) : -1, Want = CMD_ARGC() >= 6 ? atoi(CMD_ARGV(5)) : -1;
	if (St && !stricmp(What.c_str(), "close"))
	{
		St->Clinic = false;
		CVAR_SET_STRING("msscript_implant_got", "0");
		return;
	}
	int Slot = -1, Cost = -1;
	if (!St || !St->Clinic || !HasCharacter(pPlayer) || !Alive(pPlayer))
		Why = "The doctor cannot do that now.";
	else if (!stricmp(What.c_str(), "install"))
	{
		if (!MSImplant_Fit(pPlayer, A, Slot, Cost) || Slot != B || Cost != Want)
			Why = "Your things have moved. Choose the implant again.";
		else
		{
			msstring Name = CellName(pPlayer, A);
			bool WasDoctor = St->Doctor;
			St->Doctor = true;
			if (MSImplant_Install(pPlayer, A, Why))
				Done = UTIL_VarArgs("%s is installed in your %s.", Name.c_str(), MSImplant_SlotName(Slot));
			St->Doctor = WasDoctor;
		}
	}
	else if (!stricmp(What.c_str(), "remove"))
	{
		if (A < 0 || A >= MSIMP_SLOTS || MSImplant_Installed(pPlayer, A) < 0 || MSImplant_Installed(pPlayer, A) != B)
			Why = "Your things have moved. Choose the implant again.";
		else
		{
			msstring Name = CellName(pPlayer, B);
			if (Remove(pPlayer, A, Why, true))
				Done = UTIL_VarArgs("%s is out, and back in your things.", Name.c_str());
		}
	}
	if (St)
		St->NextSend = 0;
	if (Done.len())
		MSInvWindow_Implants(pPlayer);
	else if (!Why.len())
		Why = "The doctor cannot do that now.";
	char Answer[160];
	_snprintf(Answer, sizeof(Answer) - 1, "%d %s", Done.len() ? 0 : 1, Done.len() ? Done.c_str() : Why.c_str());
	Answer[sizeof(Answer) - 1] = 0;
	CVAR_SET_STRING("msscript_implant_got", Answer);
}
// Once, as the plugin attaches
void MSImplant_Register()
{
	CVAR_REGISTER(&s_Anywhere);
	CVAR_REGISTER(&s_RpActives);
	CVAR_REGISTER(&s_GotCvar);
	REG_SVR_COMMAND("msscript_implant_open", Cmd_Open);
	REG_SVR_COMMAND("msscript_implant_clinic", Cmd_Clinic);
	REG_SVR_COMMAND("msscript_implant", Cmd_Implant);
}
