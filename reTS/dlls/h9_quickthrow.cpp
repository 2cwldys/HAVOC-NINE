// H9 quick throw: the key J (ms_ability grenade) throws a grenade while the weapon stays in the hands (h9_quickthrow.h).
//
// The grenade is TS's own: CM61Grenade made by TSThrowM61, with the aim and force of TS's overhand hand throw (TSGrenadeThrowAim,
// CTSGun::GrenadeIdle's), its tumble and its 3 s fuse, so its blast, damage and who it hurts are those of a grenade thrown by hand. It
// leaves from the left hand (HandOf), not from the eyes. His model plays TS's own throw (TSA_GRENADE, the hand throw's), the pin is
// heard, and an H9 game (_h9qt 1 in its userinfo) gets H9QThrow: in its view the weapon stays raised and the left arm comes up with the
// grenade and tosses it (cl_dll/h9_quickthrow.cpp, the wrist's mechanism). The weapon in the hands is never switched or held, so its
// clip, rounds, mode and attachments stay as they were and it fires as ever. One throw at most every QT_GAP seconds.
//
// Who TS's grenade hurts (thrown by hand or by the key, every M61 that goes off, H9Grenade_*): on the maps the plugin says (msscript:
// Apollo RP's roleplay maps and the adventure's, H9QT_BLAST_ENEMIESONLY) and with h9_grenade_enemiesonly 1 (the default) enemies only.
// Never the thrower, a player the game rules call his teammate (PlayerRelationship: the team of a team game, Apollo RP's job teams and its
// player-made factions, h9_factions.cpp) or one of his squad (the physics key h9grp, the group number Apollo RP's ARP_H9Tags sets). A
// plugin with creatures of its own (msscript) deals them its own damage through SetGrenadeHooks, and TS's blast leaves them alone.
// Elsewhere (TS and match maps), or 0: TS's own blast, everyone in reach as the game's friendly fire says, the thrower too.
//
// Where the key throws what: msscript takes ms_ability on its maps (adventure, roleplay, survival) and asks this library through
// H9QuickThrow_GetInterface: a grenade he carries first, then one of his inventory's. Elsewhere (TS and match maps) the command comes
// here: the grenade he carries, one of them used up; none carried, he is told so.
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "weapons.h"
#include "ts_gun.h"
#include "ts_weapons.h"
#include "gamerules.h"
#include "h9_quickthrow.h"

#include <stdlib.h>
#include <string.h>
#define H9UINFO_SERVER
#include "h9_uinfo.h" // the one-flag userinfo keys, packed in _h9f or not

extern int gmsgTSWeaponStatus; // ts_gun.cpp

#define QT_GAP 0.6f   // seconds from one quick throw to the next: the left arm's toss and its way down
#define QT_FUSE 3.0f  // TS's own fuse, from the throw (CTSGun::GrenadeIdle)
#define QT_SPIN 200.0f // TS's overhand tumble (avelocity.x)

static int gmsgH9QThrow = 0;
static float s_nextThrow[MAX_PLAYERS + 1]; // when each player may throw again

// 1: TS's grenade, thrown by hand or by the key J, hurts enemies only on roleplay and adventure maps: never the thrower, a player of his team
// or of his squad. 0: TS's own there too (everyone in reach, the thrower too; teammates as the game's friendly fire says)
static cvar_t h9_grenade_enemiesonly = {"h9_grenade_enemiesonly", "1", FCVAR_SERVER}; // h9_grenade_enemiesonly: 1 grenades hurt enemies only on roleplay and adventure maps, 0 TS's own blast

void H9QuickThrow_Init()
{
	CVAR_REGISTER(&h9_grenade_enemiesonly);
}

void H9QuickThrow_Messages()
{
	gmsgH9QThrow = REG_USER_MSG("H9QThrow", 1); // byte: 0, reserved
}

static CBasePlayer* PlayerOf(edict_t* ent)
{
	if (ent == nullptr || ent->free || ent->pvPrivateData == nullptr || !(ent->v.flags & FL_CLIENT))
		return nullptr;
	CBaseEntity* p = CBaseEntity::Instance(ent);
	return (p != nullptr && p->IsPlayer()) ? static_cast<CBasePlayer*>(p) : nullptr;
}

// Whether he may throw now: alive, in play, not a Mech (fuser4), not frozen, his own hand throw not under way, the last throw over
static bool CanThrow(CBasePlayer* p)
{
	if (!p->IsAlive() || p->pev->iuser1 != 0 || p->pev->fuser4 != 0 || (p->pev->flags & FL_FROZEN))
		return false;
	const int idx = p->entindex();
	if (idx >= 1 && idx <= MAX_PLAYERS && gpGlobals->time < s_nextThrow[idx] && s_nextThrow[idx] - gpGlobals->time <= QT_GAP)
		return false;
	CTSGun* gun = GetPlayerTSGun(p);
	if (gun != nullptr && gun->m_weaponType == TSW_M61 && gun->m_burstOrPhase != 0)
		return false; // the pin of the grenade in his hand is out, or it is on its way
	return true;
}

// Where the grenade leaves his hand: the left one, as his view shows it, a little under the eyes and in front of them; from the eyes when
// a wall is closer
static Vector HandOf(CBasePlayer* p)
{
	UTIL_MakeVectors(p->pev->v_angle);
	const Vector eyes = p->pev->origin + p->pev->view_ofs;
	const Vector hand = eyes + gpGlobals->v_forward * 16.0f + gpGlobals->v_right * -8.0f - gpGlobals->v_up * 4.0f;
	TraceResult tr;
	UTIL_TraceLine(eyes, hand, ignore_monsters, p->edict(), &tr);
	return (tr.flFraction < 1.0f || tr.fStartSolid) ? eyes : hand;
}

// The throw seen and heard
static void Look(CBasePlayer* p)
{
	p->m_TSAnim.Animate(p, TSA_GRENADE); // TS's own throw on his model, the legs going on (as CTSGun::GrenadeIdle plays it)
	const int idx = p->entindex();
	if (idx >= 1 && idx <= MAX_PLAYERS)
		s_nextThrow[idx] = gpGlobals->time + QT_GAP;
	EMIT_SOUND_DYN(p->edict(), CHAN_ITEM, "weapons/gr_pull.wav", 0.8f, ATTN_NORM, 0, PITCH_NORM);
	if (gmsgH9QThrow == 0 || (p->pev->flags & FL_FAKECLIENT))
		return;
	const char* knows = H9UInfo_Get(g_engfuncs.pfnGetInfoKeyBuffer(p->edict()), "_h9qt");
	if (knows == nullptr || knows[0] < '1')
		return; // a game without the view's part: an unknown message would drop it
	MESSAGE_BEGIN(MSG_ONE, gmsgH9QThrow, nullptr, p->pev);
	WRITE_BYTE(0);
	MESSAGE_END();
}

// TS's grenade thrown from his hand as TS's overhand throw throws it
static bool Launch(CBasePlayer* p)
{
	const Vector from = HandOf(p);
	const float force = TSGrenadeThrowAim(p); // gpGlobals->v_forward is the throw's
	CBaseEntity* grenade = TSThrowM61(p->pev, from, gpGlobals->v_forward * force + p->pev->velocity, QT_FUSE);
	if (grenade == nullptr)
		return false;
	grenade->pev->avelocity.x = QT_SPIN;
	return true;
}

// One of the grenades he carries used up, as TS's throw uses it up (CTSGun::GrenadeIdle): the last one leaves his weapons
static void UseOne(CBasePlayer* p, CTSGun* gun)
{
	const bool inHand = gun->m_weaponType == TSW_M61;
	int& count = inHand ? gun->m_iClip : gun->m_items[TSW_M61].clip;
	count--;
	if (count < 1)
		gun->DropWeapon(TSW_M61, true); // in the hands: the next best weapon comes out, as after TS's last throw
	else if (gmsgTSWeaponStatus != 0)
	{
		// the weapon bar's count (UpdateClientData sends a slot only when it comes or goes)
		MESSAGE_BEGIN(MSG_ONE, gmsgTSWeaponStatus, nullptr, p->pev);
		WRITE_BYTE(TSW_M61);
		WRITE_BYTE(1);
		WRITE_BYTE(count & 0xFF);
		MESSAGE_END();
	}
	p->SetPlayerSpeed(GetSpeedBySlots(p)); // the slots it took are free
}

static int Carries(CBasePlayer* p, CTSGun* gun)
{
	if (gun == nullptr || !gun->IsOwned(TSW_M61))
		return 0;
	return gun->m_weaponType == TSW_M61 ? gun->m_iClip : gun->m_items[TSW_M61].clip;
}

static int Api_ThrowCarried(edict_t* ent)
{
	CBasePlayer* p = PlayerOf(ent);
	if (p == nullptr)
		return -1;
	CTSGun* gun = GetPlayerTSGun(p);
	if (Carries(p, gun) < 1)
		return 0;
	if (!CanThrow(p) || !Launch(p))
		return -1;
	UseOne(p, gun);
	Look(p);
	return 1;
}

static int Api_ThrowTS(edict_t* ent)
{
	CBasePlayer* p = PlayerOf(ent);
	if (p == nullptr || !CanThrow(p) || !Launch(p))
		return -1;
	Look(p);
	return 1;
}

static int Api_Show(edict_t* ent, float* hand)
{
	CBasePlayer* p = PlayerOf(ent);
	if (p == nullptr || !CanThrow(p))
		return -1;
	if (hand != nullptr)
	{
		const Vector at = HandOf(p);
		hand[0] = at.x, hand[1] = at.y, hand[2] = at.z;
	}
	Look(p);
	return 1;
}

bool H9QuickThrow_ClientCommand(edict_t* pEntity)
{
	if (!FStrEq(CMD_ARGV(0), "ms_ability"))
		return false;
	if (CMD_ARGC() < 2 || !FStrEq(CMD_ARGV(1), "grenade"))
		return true; // the class ability and the super are the adventure's (msscript)
	CBasePlayer* p = PlayerOf(pEntity);
	if (p == nullptr || !p->IsAlive() || p->pev->iuser1 != 0)
		return true;
	const int thrown = Api_ThrowCarried(pEntity);
	if (thrown == 0)
		ClientPrint(p->pev, HUD_PRINTCENTER, "You carry no grenade.");
	return true;
}

//
// The grenade going off: who it spares
//
static int (*s_hookBlast)(edict_t* thrower, const float* at);
static int (*s_hookOwns)(edict_t* ent);
static bool s_blasting = false;   // between BlastBegin and BlastEnd
static bool s_pluginHurts = false; // the plugin dealt its damage to its own creatures this blast
static bool s_enemiesOnly = false; // the plugin says this map's grenades hurt enemies only (its roleplay and adventure maps)
static EHANDLE s_thrower;          // the player who threw it, or none
static entvars_t* s_grenade;       // the grenade going off: another blast it sets off is not its own

static void Api_SetGrenadeHooks(int (*blast)(edict_t*, const float*), int (*owns)(edict_t*))
{
	s_hookBlast = blast;
	s_hookOwns = owns;
}

// The squad he is in here (the physics key h9grp, ARP_H9Tags), 0 for none
static int SquadOf(CBaseEntity* p)
{
	const char* g = g_engfuncs.pfnGetPhysicsKeyValue(p->edict(), "h9grp");
	return g != nullptr ? atoi(g) : 0;
}

void H9Grenade_BlastBegin(CBaseEntity* grenade, const Vector& at)
{
	s_blasting = true;
	s_pluginHurts = false;
	s_enemiesOnly = false;
	s_thrower = nullptr;
	s_grenade = grenade != nullptr ? grenade->pev : nullptr;
	edict_t* owner = grenade != nullptr ? grenade->pev->owner : nullptr;
	CBasePlayer* thrower = PlayerOf(owner);
	if (thrower != nullptr)
		s_thrower = thrower;
	if (s_hookBlast != nullptr)
	{
		const float where[3] = {at.x, at.y, at.z};
		const int done = s_hookBlast(thrower != nullptr ? thrower->edict() : nullptr, where);
		s_pluginHurts = (done & H9QT_BLAST_CREATURES) != 0;
		s_enemiesOnly = (done & H9QT_BLAST_ENEMIESONLY) != 0;
	}
}

bool H9Grenade_Spares(CBaseEntity* victim, entvars_t* inflictor)
{
	if (!s_blasting || victim == nullptr || inflictor == nullptr || inflictor != s_grenade)
		return false;
	if (!victim->IsPlayer())
		return s_pluginHurts && s_hookOwns != nullptr && s_hookOwns(victim->edict()) != 0;
	CBaseEntity* thrower = s_thrower;
	if (!s_enemiesOnly || h9_grenade_enemiesonly.value == 0 || thrower == nullptr)
		return false;
	if (victim == thrower)
		return true;
	if (g_pGameRules != nullptr && g_pGameRules->PlayerRelationship(thrower, victim) == GR_TEAMMATE)
		return true;
	const int squad = SquadOf(thrower);
	return squad != 0 && squad == SquadOf(victim);
}

void H9Grenade_BlastEnd()
{
	s_blasting = false;
	s_pluginHurts = false;
	s_enemiesOnly = false;
	s_thrower = nullptr;
	s_grenade = nullptr;
}

static const h9quickthrow_api_t s_api = {H9QUICKTHROW_API_VERSION, Api_ThrowCarried, Api_ThrowTS, Api_Show, Api_SetGrenadeHooks};

extern "C" DLLEXPORT const h9quickthrow_api_t* H9QuickThrow_GetInterface(int version)
{
	return (version == 1 || version == H9QUICKTHROW_API_VERSION) ? &s_api : nullptr;
}
