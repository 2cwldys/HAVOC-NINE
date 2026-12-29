// ---- H9 Strategy: the man at an MG Tower's gun (docs\STRATEGY.txt 5.4) and at an Anti-Tank Gun's -----------------------------------------
//
// THE ANTI-TANK GUN (kind 19) has the same man, who sits beside its breech: all of the following is true of both, a tower being either
// (h9_vehicle_calc.h TowerGun has the numbers of each). st_atgun_man: 0 nobody sits at it, 1 the side's soldier, 2 a player may take it too.
//
// A tower is the plugin's (src\st_build.sma): an entity "turret" with iuser1 = its kind (5) and iuser2 its state (1 finished); it aims and
// fires by itself. A tower whose model has room for a man (it has attachments) gets one here: h9_tower_man, one entity a tower, that
// nobody is sent. It is what can be hit of him over the rail, and it tells the clients who stands there (H9VehCrew, the vehicles' message:
// cl_dll/h9_vehcrew.cpp draws him with his hands on the grips, and he turns with the gun).
//
//   Nobody took the gun: the side's own soldier (H9Vehicle_SideModel). Shot, he falls, and the gun is empty for st_tower_man_back seconds:
//   the time he is back is written to the tower's fuser4, and the plugin neither aims nor fires before it.
//   A player of its side took it (E; st_tower_man 1): his number is the tower's euser1, the plugin turns the gun where he looks and fires
//   while he holds attack. He stands at the gun, what hits the man hits him, E gets him down. Killed there, the gun is empty as well.
//
// The tower gone or destroyed: the soldier falls as a body beside it, a player is thrown clear and hurt.
#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "monsters.h" // HITGROUP_HEAD
#include "weapons.h"
#include "player.h"
#include "UserMessages.h"
#include "studio.h"
#include "h9_vehicle.h"
#include "h9_vehicle_calc.h" // TowerEye
#include "h9_towerman.h"

extern int g_iH9VehCrewMsg;
extern cvar_t friendlyfire;

using h9veh::TowerGun;
using h9veh::TowerGunOf;

static cvar_t st_tower_man_hp = {"st_tower_man_hp", "100", FCVAR_SERVER}; // health of the soldier at an MG Tower's gun, an Anti-Tank Gun's

static const int kDone = 1, kRazing = 2; // include\st_field.inc: ST_BSTATE_DONE, ST_BSTATE_RAZING
static const float kReach = 110; // units from which E takes the gun
static const float kTap = 0.4f;  // seconds: a tap of E takes it, a longer press is a repair's or the wheel menu's

static float Cvar(const char* name, float missing)
{
	const cvar_t* c = CVAR_GET_POINTER(name);
	return c ? c->value : missing;
}

// Whether a soldier is at such a building's gun at all, and whether a player may take it.
static bool Manned(const TowerGun& g) { return g.kind != h9veh::TOWER_AT || Cvar("st_atgun_man", 2) >= 1; }
static bool ForPlayers(const TowerGun& g) { return g.kind == h9veh::TOWER_AT ? Cvar("st_atgun_man", 2) >= 2 : Cvar("st_tower_man", 1) != 0; }

// His body, from the gun to the ground.
class CH9TowerBody : public CBaseAnimating
{
public:
	void Spawn() override
	{
		pev->movetype = MOVETYPE_TOSS;
		pev->solid = SOLID_NOT;
		pev->takedamage = DAMAGE_NO;
		pev->gravity = 1;
		const int seq = LookupSequence(RANDOM_LONG(0, 1) ? "normal_die1" : "normal_die2");
		pev->sequence = seq > 0 ? seq : 0;
		pev->frame = 0;
		ResetSequenceInfo();
		pev->framerate = 1;
		UTIL_SetSize(pev, Vector(-4, -4, -36), Vector(4, 4, 0));
		SetThink(&CH9TowerBody::FallThink);
		pev->nextthink = gpGlobals->time + 0.1f;
		m_flGone = gpGlobals->time + 15;
	}
	void EXPORT FallThink()
	{
		if (!m_fSequenceFinished)
			StudioFrameAdvance();
		if ((pev->flags & FL_ONGROUND) != 0)
			pev->velocity = g_vecZero;
		pev->nextthink = gpGlobals->time + 0.1f;
		if (gpGlobals->time > m_flGone)
			UTIL_Remove(this);
	}
	float m_flGone = 0;
};
LINK_ENTITY_TO_CLASS(h9_tower_body, CH9TowerBody);

class CH9TowerMan : public CBaseEntity
{
public:
	void Spawn() override;
	int ObjectCaps() override { return FCAP_DONT_SAVE; }
	int BloodColor() override { return BLOOD_COLOR_RED; }
	void Use(CBaseEntity* pActivator, CBaseEntity* pCaller, USE_TYPE useType, float value) override;
	bool OnControls(entvars_t* pevTest) override
	{
		CBasePlayer* p = Gunner();
		return p && p->pev == pevTest;
	}
	void TraceAttack(entvars_t* pevAttacker, float flDamage, Vector vecDir, TraceResult* ptr, int bitsDamageType) override;
	bool TakeDamage(entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType) override;
	void OnFreeEntPrivateData() override;
	void EXPORT ManThink();

	bool Start(CBaseEntity* pTower);
	CBaseEntity* Tower() { return m_hTower; }
	const TowerGun& Gun() const { return *m_pGun; }

private:
	CBasePlayer* Gunner() { return static_cast<CBasePlayer*>(static_cast<CBaseEntity*>(m_hGunner)); }
	bool Up();                    // the tower stands finished, still ours
	bool Empty();                 // its soldier was shot and the next is not there yet
	float Yaw();                  // where the gun points
	void Place();
	void Take(CBasePlayer* pPlayer);
	void Free(CBasePlayer* pPlayer);
	void Leave(bool dead);
	bool ExitSpot(CBasePlayer* pPlayer, Vector& spot);
	void Shot(const Vector& from);
	void Fall(const Vector& way);
	void Tell(bool always);

	EHANDLE m_hTower, m_hGunner;
	const TowerGun* m_pGun = TowerGunOf(h9veh::TOWER_MG);
	int m_iTower = 0, m_iSaid = -1;
	float m_flSay = 0, m_flHurt = 0;
	bool m_bUp = false;
};
LINK_ENTITY_TO_CLASS(h9_tower_man, CH9TowerMan);

void CH9TowerMan::Spawn()
{
	pev->classname = MAKE_STRING("h9_tower_man");
	pev->movetype = MOVETYPE_NONE;
	pev->solid = SOLID_NOT;
	pev->effects |= EF_NODRAW;
	pev->takedamage = DAMAGE_NO;
}

bool CH9TowerMan::Start(CBaseEntity* pTower)
{
	m_hTower = pTower;
	if (const TowerGun* g = TowerGunOf(pTower->pev->iuser1))
		m_pGun = g;
	m_iTower = pTower->entindex();
	pev->owner = pTower->edict(); // the tower's own traces pass through him
	pev->team = pTower->pev->team;
	pev->health = pev->max_health = V_max(st_tower_man_hp.value, 1.0f);
	UTIL_SetSize(pev, Vector(-Gun().half, -Gun().half, Gun().low), Vector(Gun().half, Gun().half, Gun().high));
	Place();
	SetThink(&CH9TowerMan::ManThink);
	pev->nextthink = gpGlobals->time + 0.1f;
	return true;
}

bool CH9TowerMan::Up()
{
	CBaseEntity* t = m_hTower;
	return t && t->pev->iuser1 == Gun().kind && Manned(Gun()) && (t->pev->iuser2 == kDone || t->pev->iuser2 == kRazing);
}

bool CH9TowerMan::Empty()
{
	CBaseEntity* t = m_hTower;
	return !t || t->pev->fuser4 > gpGlobals->time;
}

float CH9TowerMan::Yaw()
{
	CBaseEntity* t = m_hTower;
	return t ? t->pev->angles.y + t->pev->controller[0] * 360.0f / 255.0f : 0;
}

void CH9TowerMan::Place()
{
	CBaseEntity* t = m_hTower;
	if (!t)
		return;
	const float yaw = Yaw() * (float)(M_PI / 180.0);
	const TowerGun& g = Gun();
	const Vector ahead(cosf(yaw), sinf(yaw), 0), aside(-ahead.y, ahead.x, 0);
	const bool there = Up() && (Gunner() || !Empty());
	if (!there)
		pev->solid = SOLID_NOT;
	else if (pev->solid == SOLID_NOT)
	{
		// not into somebody who stands on the tower just now
		bool clear = true;
		CBaseEntity* e = NULL;
		const Vector mid = t->pev->origin + Vector(0, 0, (g.low + g.high) * 0.5f);
		while (g.clear > 0 && clear && (e = UTIL_FindEntityInSphere(e, mid, g.clear)) != NULL)
			clear = !(e->IsPlayer() && e->pev->solid != SOLID_NOT && e->pev->absmin.z < pev->origin.z + g.high);
		if (clear)
			pev->solid = SOLID_BBOX;
	}
	pev->takedamage = there && (Gunner() || Cvar("st_tower_man_back", 20) > 0) ? DAMAGE_YES : DAMAGE_NO;
	UTIL_SetOrigin(pev, t->pev->origin - ahead * g.back + aside * g.left);
	if (CBasePlayer* p = Gunner())
	{
		p->pev->velocity = g_vecZero;
		p->pev->weaponmodel = 0;
		p->pev->viewmodel = 0;
		p->pev->flags &= ~FL_ONGROUND;
		// in line with the ring sight of a gun that points where he looks, as his own screen has it (cl_dll/h9_vehicle_view.cpp)
		float out, left, up;
		const float look = p->pev->v_angle.y * (float)(M_PI / 180.0);
		h9veh::TowerEye(g, V_max(g.down, V_min(g.up, -p->pev->v_angle.x)), out, left, up);
		Vector eye = t->pev->origin + Vector(cosf(look), sinf(look), 0) * out + Vector(-sinf(look), cosf(look), 0) * left;
		eye.z = t->pev->origin.z + up - p->pev->view_ofs.z;
		if (H9Vehicle_CmdBehind(p->entindex(), up)) // the camera behind him: the rounds go along its line (st_build.sma's tower_manned begins at his eye)
		{
			const h9veh::V3 over = h9veh::ViewUp(p->pev->v_angle.x, p->pev->v_angle.y);
			eye = eye + Vector(over.x, over.y, over.z) * V_max(0.0f, V_min(up, h9veh::TOWER_OVER));
		}
		UTIL_SetOrigin(p->pev, eye);
	}
}

void CH9TowerMan::ManThink()
{
	CBaseEntity* t = m_hTower;
	if (!Up())
	{
		if (CBasePlayer* p = Gunner())
		{
			entvars_t* by = t && t->pev->enemy ? VARS(t->pev->enemy) : pev;
			Leave(false);
			p->pev->velocity = p->pev->velocity + Vector(0, 0, 160);
			p->TakeDamage(pev, by, 40, DMG_BLAST | DMG_NEVERGIB);
		}
		else if (m_bUp && pev->solid != SOLID_NOT && (!t || t->pev->iuser2 == 3))
			Fall(g_vecZero);
		if (t)
		{
			t->pev->fuser4 = 0;
			Tell(false);
		}
		SetThink(NULL);
		UTIL_Remove(this);
		return;
	}
	m_bUp = true;
	pev->team = t->pev->team;
	CBasePlayer* p = Gunner();
	if (p && (!p->IsAlive() || p->m_pTank != this))
	{
		if (p->m_pTank == this)
			p->m_pTank = NULL;
		m_hGunner = NULL;
		t->pev->euser1 = NULL;
		p = NULL;
	}
	if (p && (!ForPlayers(Gun()) || p->pev->team != t->pev->team))
	{
		Leave(false);
		p = NULL;
	}
	if (pev->health < pev->max_health && gpGlobals->time > m_flHurt + 15)
		pev->health = pev->max_health;
	Place();
	Tell(false);
	pev->nextthink = gpGlobals->time + (p ? 0.01f : 0.1f);
}

// Who stands there, as a vehicle's crew is told (h9_vehicle.cpp SendCrew): when it changes and twice a second.
void CH9TowerMan::Tell(bool always)
{
	CBaseEntity* t = m_hTower;
	if (!t || !g_iH9VehCrewMsg)
		return;
	CBasePlayer* p = Gunner();
	const int side = H9Vehicle_SideModel(t->pev->team);
	const int now = !Up() ? 0 : p ? p->entindex() | (p->pev->skin & 255) << 8 | (p->pev->body & 255) << 16 : Empty() || !side ? 0 : -side;
	if (!always && now == m_iSaid && (now == 0 || gpGlobals->time < m_flSay))
		return;
	m_iSaid = now;
	m_flSay = gpGlobals->time + 0.5f;
	MESSAGE_BEGIN(MSG_PVS, g_iH9VehCrewMsg, t->pev->origin + Vector(0, 0, 90));
	WRITE_SHORT(m_iTower);
	WRITE_BYTE(now ? 1 : 0);
	WRITE_BYTE(now < 0 ? 1 : 0);
	if (now > 0)
	{
		WRITE_BYTE(now & 255);
		WRITE_BYTE(now >> 8 & 255);
		WRITE_BYTE(now >> 16 & 255);
	}
	else if (now < 0)
	{
		WRITE_BYTE(0);
		WRITE_SHORT(-now);
		WRITE_BYTE(0);
		WRITE_BYTE(0);
	}
	MESSAGE_END();
}

void CH9TowerMan::Use(CBaseEntity* pActivator, CBaseEntity* pCaller, USE_TYPE useType, float value)
{
	if (!pActivator || !pActivator->IsPlayer())
		return;
	CBasePlayer* pPlayer = static_cast<CBasePlayer*>(pActivator);
	if (useType == USE_OFF) // E, death, a disconnect: the player code clears m_pTank after this
	{
		if (Gunner() == pPlayer)
			Leave(!pPlayer->IsAlive());
		return;
	}
	if (useType == USE_SET && value == 2)
	{
		// every frame at the gun (PostThink). The player code never sees E here, ItemPostFrame goes back at once while m_pTank is set: read as
		// h9_car.cpp does. The press is used up, or its release beside the tower would be the tap that takes the gun again
		if (Gunner() == pPlayer && (pPlayer->m_afButtonPressed & IN_USE) != 0)
		{
			pPlayer->m_afButtonPressed &= ~IN_USE;
			Leave(false);
		}
		return;
	}
	if (!Up() || !ForPlayers(Gun()) || !pPlayer->IsAlive() || pPlayer->m_pTank != NULL || Gunner() == pPlayer)
		return;
	if (pPlayer->pev->team != pev->team)
		ClientPrint(pPlayer->pev, HUD_PRINTCENTER, UTIL_VarArgs("This is the enemy's %s", Gun().title));
	else if (CBasePlayer* p = Gunner())
		ClientPrint(pPlayer->pev, HUD_PRINTCENTER, UTIL_VarArgs("%s has this gun", STRING(p->pev->netname)));
	else
		Take(pPlayer);
}

void CH9TowerMan::Take(CBasePlayer* pPlayer)
{
	m_hGunner = pPlayer;
	m_hTower->pev->euser1 = pPlayer->edict();
	pPlayer->m_pTank = this;
	if (pPlayer->m_pActiveItem)
		pPlayer->m_pActiveItem->Holster();
	pPlayer->pev->weaponmodel = 0;
	pPlayer->pev->viewmodel = 0;
	pPlayer->m_iHideHUD |= HIDEHUD_WEAPONS;
	pPlayer->pev->solid = SOLID_NOT; // what can be hit of him is this entity
	pPlayer->pev->movetype = MOVETYPE_NONE;
	pPlayer->pev->velocity = g_vecZero;
	pPlayer->pev->takedamage = DAMAGE_AIM;
	Place();
	Tell(true);
	MESSAGE_BEGIN(MSG_ONE, gmsgShowMenu, NULL, pPlayer->pev); // a menu left open (the kit's) would hide a third of what he aims at
	WRITE_SHORT(0);
	WRITE_CHAR(0);
	WRITE_BYTE(0);
	WRITE_STRING("");
	MESSAGE_END();
	ClientPrint(pPlayer->pev, HUD_PRINTCENTER, UTIL_VarArgs("%s\nattack fires, the mouse aims, reload changes the camera, use gets down", Gun().title));
	pev->nextthink = gpGlobals->time;
}

void CH9TowerMan::Free(CBasePlayer* pPlayer)
{
	pPlayer->pev->solid = SOLID_SLIDEBOX;
	pPlayer->pev->movetype = MOVETYPE_WALK;
	pPlayer->pev->velocity = g_vecZero;
	pPlayer->m_iHideHUD &= ~HIDEHUD_WEAPONS;
	if (pPlayer->m_pTank == this)
		pPlayer->m_pTank = NULL;
}

// Beside the tower, first behind the gun, then round and farther out: where a standing man fits, on the floor there.
bool CH9TowerMan::ExitSpot(CBasePlayer* pPlayer, Vector& spot)
{
	CBaseEntity* t = m_hTower;
	const Vector at = t ? t->pev->origin : pev->origin;
	const float yaw = Yaw() + 180;
	static const float turn[12] = {0, 30, -30, 60, -60, 90, -90, 120, -120, 150, -150, 180};
	static const float away[3] = {62, 90, 130};
	for (float d : away)
		for (float a : turn)
		{
			const float r = (yaw + a) * (float)(M_PI / 180.0);
			const Vector top = at + Vector(cosf(r) * d, sinf(r) * d, 60);
			TraceResult tr;
			UTIL_TraceHull(top, top - Vector(0, 0, 110), dont_ignore_monsters, human_hull, pPlayer->edict(), &tr);
			if (tr.fStartSolid || tr.fAllSolid || tr.flFraction >= 1.0f)
				continue;
			const Vector stand = tr.vecEndPos;
			UTIL_TraceLine(at + Vector(0, 0, 95), stand, ignore_monsters, t ? t->edict() : edict(), &tr);
			if (tr.flFraction < 1.0f && (!t || tr.pHit != t->edict()))
				continue;
			spot = stand;
			return true;
		}
	return false;
}

void CH9TowerMan::Leave(bool dead)
{
	CBasePlayer* pPlayer = Gunner();
	if (!pPlayer)
		return;
	CBaseEntity* t = m_hTower;
	Vector spot;
	if (!ExitSpot(pPlayer, spot))
		spot = (t ? t->pev->origin : pev->origin) + Vector(0, 0, 155); // over it, the last resort
	m_hGunner = NULL;
	if (t)
		t->pev->euser1 = NULL;
	Free(pPlayer);
	UTIL_SetOrigin(pPlayer->pev, spot);
	if (!dead)
	{
		pPlayer->pev->takedamage = DAMAGE_AIM;
		pPlayer->EquipWeapon();
	}
	else if (t)
	{
		// shot at the gun: he falls from it, and it is empty for a while
		TraceResult tr;
		UTIL_TraceHull(spot, spot + Vector(0, 0, 60), dont_ignore_monsters, human_hull, pPlayer->edict(), &tr);
		if (!tr.fStartSolid && !tr.fAllSolid)
			UTIL_SetOrigin(pPlayer->pev, tr.vecEndPos);
		Vector out = spot - t->pev->origin;
		out.z = 0;
		pPlayer->pev->velocity = out.Normalize() * 90;
		t->pev->fuser4 = gpGlobals->time + V_max(Cvar("st_tower_man_back", 20), 0.0f);
	}
	Tell(true);
	pev->nextthink = gpGlobals->time;
}

void CH9TowerMan::TraceAttack(entvars_t* pevAttacker, float flDamage, Vector vecDir, TraceResult* ptr, int bitsDamageType)
{
	const bool head = ptr->vecEndPos.z > pev->origin.z + Gun().head;
	if (CBasePlayer* p = Gunner())
	{
		TraceResult tr = *ptr;
		tr.pHit = p->edict();
		tr.iHitgroup = head ? HITGROUP_HEAD : HITGROUP_CHEST;
		p->TraceAttack(pevAttacker, flDamage, vecDir, &tr, bitsDamageType);
		return;
	}
	CBaseEntity::TraceAttack(pevAttacker, head ? flDamage * 3 : flDamage, vecDir, ptr, bitsDamageType);
}

// Whose fire it is: a player's, a soldier's, a vehicle's, a building's (as h9_vehicle.cpp H9VehBlameSide).
static int SideOf(entvars_t* p)
{
	return p && p->team > 0 && ((p->flags & (FL_CLIENT | FL_MONSTER)) != 0 || !strncmp(STRING(p->classname), "h9_veh_", 7) ||
		!strcmp(STRING(p->classname), "st_building") || !strcmp(STRING(p->classname), "turret")) ? p->team : 0;
}

bool CH9TowerMan::TakeDamage(entvars_t* pevInflictor, entvars_t* pevAttacker, float flDamage, int bitsDamageType)
{
	if (CBasePlayer* p = Gunner())
	{
		const bool hurt = p->TakeDamage(pevInflictor, pevAttacker, flDamage, bitsDamageType);
		if (Gunner())
			p->pev->velocity = g_vecZero;
		return hurt;
	}
	if (pev->takedamage == DAMAGE_NO || pev->solid == SOLID_NOT)
		return false;
	const int by = SideOf(pevAttacker) ? SideOf(pevAttacker) : SideOf(pevInflictor);
	if (by == pev->team && friendlyfire.value == 0)
		return false;
	m_flHurt = gpGlobals->time;
	pev->health -= flDamage;
	if (pev->health > 0)
		return true;
	Shot(pevInflictor ? pevInflictor->origin : pev->origin);
	return true;
}

void CH9TowerMan::Shot(const Vector& from)
{
	CBaseEntity* t = m_hTower;
	Vector way = pev->origin - from;
	way.z = 0;
	Fall(way);
	pev->health = pev->max_health = V_max(st_tower_man_hp.value, 1.0f);
	pev->solid = SOLID_NOT;
	pev->takedamage = DAMAGE_NO;
	if (t)
		t->pev->fuser4 = gpGlobals->time + V_max(Cvar("st_tower_man_back", 20), 0.0f);
	Tell(true);
}

void CH9TowerMan::Fall(const Vector& way)
{
	CBaseEntity* t = m_hTower;
	const int model = H9Vehicle_SideModel(pev->team);
	const char* name = model ? H9Vehicle_SideModelName(pev->team) : NULL;
	if (!name || !*name)
		return;
	const float yaw = Yaw();
	Vector out = way;
	out.z = 0;
	if (out.Length() < 1)
		out = Vector(cosf((yaw + 180) * (float)(M_PI / 180.0)), sinf((yaw + 180) * (float)(M_PI / 180.0)), 0);
	out = out.Normalize();
	CH9TowerBody* b = GetClassPtr((CH9TowerBody*)NULL);
	b->pev->classname = MAKE_STRING("h9_tower_body");
	SET_MODEL(b->edict(), name);
	b->Spawn();
	b->pev->owner = t ? t->edict() : NULL;
	b->pev->angles = Vector(0, yaw, 0);
	b->pev->velocity = out * 150 + Vector(0, 0, 130);
	UTIL_SetOrigin(b->pev, pev->origin + out * 24 + Vector(0, 0, Gun().high - 24));
}

void CH9TowerMan::OnFreeEntPrivateData()
{
	if (CBasePlayer* p = Gunner()) // removed without its tower's end: nobody stays held
	{
		m_hGunner = NULL;
		Free(p);
		if (p->IsAlive())
			p->pev->takedamage = DAMAGE_AIM;
	}
}

// ---- every finished tower gets its man ---------------------------------------------------------------------------------------------------

static float s_flNext = 0;
static EHANDLE s_man[64];

void H9TowerMan_Init() { CVAR_REGISTER(&st_tower_man_hp); }

void H9TowerMan_Precache()
{
	s_flNext = 0;
	for (EHANDLE& e : s_man)
		e = NULL;
	UTIL_PrecacheOther("h9_tower_man");
}

static CH9TowerMan* ManOf(const CBaseEntity* pTower, int* free = NULL)
{
	for (int i = 0; i < 64; i++)
	{
		CBaseEntity* e = s_man[i];
		if (!e)
		{
			if (free)
				*free = i;
			continue;
		}
		CH9TowerMan* m = static_cast<CH9TowerMan*>(e);
		if (m->Tower() == pTower)
			return m;
	}
	return NULL;
}

static bool HasRoom(CBaseEntity* t)
{
	const studiohdr_t* h = static_cast<const studiohdr_t*>(GET_MODEL_PTR(t->edict()));
	return h && h->numattachments > 0; // the tower with room for a man has its muzzle as one, the first tower's model has none
}

void H9TowerMan_Frame()
{
	if (gpGlobals->time < s_flNext && s_flNext < gpGlobals->time + 1)
		return;
	s_flNext = gpGlobals->time + 0.5f;
	CBaseEntity* t = NULL;
	while ((t = UTIL_FindEntityByClassname(t, "turret")) != NULL)
	{
		int free = -1;
		const TowerGun* g = TowerGunOf(t->pev->iuser1);
		if (!g || !Manned(*g) || t->pev->iuser2 != kDone || !H9Vehicle_SideModel(t->pev->team) || ManOf(t, &free) || free < 0 || !HasRoom(t))
			continue;
		CH9TowerMan* m = GetClassPtr((CH9TowerMan*)NULL);
		m->Spawn();
		m->Start(t);
		s_man[free] = m;
	}
}

static CBaseEntity* AimedAt(CBasePlayer* pPlayer)
{
	if (!pPlayer)
		return NULL;
	const Vector eye = pPlayer->pev->origin + pPlayer->pev->view_ofs;
	UTIL_MakeVectors(pPlayer->pev->v_angle);
	TraceResult tr;
	UTIL_TraceLine(eye, eye + gpGlobals->v_forward * kReach, dont_ignore_monsters, pPlayer->edict(), &tr);
	if (tr.flFraction >= 1.0f || FNullEnt(tr.pHit))
		return NULL;
	CBaseEntity* hit = CBaseEntity::Instance(tr.pHit);
	for (EHANDLE& h : s_man)
	{
		CBaseEntity* e = h;
		if (e && (e == hit || static_cast<CH9TowerMan*>(e)->Tower() == hit))
			return ForPlayers(static_cast<CH9TowerMan*>(e)->Gun()) ? e : NULL;
	}
	return NULL;
}

CBaseEntity* H9TowerMan_Of(const edict_t* pTower)
{
	for (EHANDLE& h : s_man)
	{
		CBaseEntity* e = h;
		if (e && static_cast<CH9TowerMan*>(e)->Tower() && static_cast<CH9TowerMan*>(e)->Tower()->edict() == pTower)
			return e->pev->solid != SOLID_NOT && e->pev->takedamage != DAMAGE_NO ? e : NULL;
	}
	return NULL;
}

bool H9TowerMan_Holds(CBaseEntity* pTank) { return pTank && FClassnameIs(pTank->pev, "h9_tower_man"); }

static float s_flPressed[MAX_PLAYERS + 1];
static EHANDLE s_hPressed[MAX_PLAYERS + 1];

bool H9TowerMan_UseKey(CBasePlayer* pPlayer, bool pressed, bool released)
{
	const int i = pPlayer->entindex();
	if (i < 1 || i > MAX_PLAYERS)
		return false;
	if (pressed)
	{
		s_hPressed[i] = AimedAt(pPlayer);
		s_flPressed[i] = gpGlobals->time;
	}
	CBaseEntity* e = s_hPressed[i];
	if (!e || !released)
		return false;
	s_hPressed[i] = NULL;
	if (gpGlobals->time < s_flPressed[i] || gpGlobals->time > s_flPressed[i] + kTap || AimedAt(pPlayer) != e)
		return false;
	e->Use(pPlayer, pPlayer, USE_SET, 1);
	return true;
}
