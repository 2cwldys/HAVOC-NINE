/***
*  h9_heli_ai.h -- the AI crew of a Strategy helicopter and gunship, on the server (docs/STRATEGY.txt 8.11.8).
*
*  Included once, at the end of h9_vehicle.cpp: CH9Vehicle's members for an AI pilot who flies (the flying itself is h9_heli_pilot.h, no
*  engine; dlls/tests/heli_pilot_test.cpp) and for AI soldiers at the guns that turn in its doors and under its nose.
*
*  WHO FLIES. As on the ground (h9_vehicle_ai.h): a bot in the pilot's seat or an AI driver (h9_veh_aidriver), told by h9_veh_pilot:
*    h9_veh_pilot <vehicle> go <x> <y> <z> [arrive] [speed share]     hover there
*    h9_veh_pilot <vehicle> land <x> <y> <z> [within]                 put it down: there and nowhere else (a Helipad), or on good
*                                                                    ground no farther than `within` from there
*    h9_veh_pilot <vehicle> circle <x> <y> <z> [radius] [attack 0|1]  round it; with attack he flies at it now and then
*    h9_veh_pilot <vehicle> stop | off | status
*  He is not told what no player could know: he goes where he is sent, and he looks at the ground, the buildings and the machines near him.
*  h9_heli_pilot 0: no AI flies (the plugins read this cvar to know whether this mp.dll can).
*  WHAT THE PLUGINS SEE: vuser4 and vuser3 as on the ground; pev fuser4: 0 it stands, else its height over what is under it (1 or more).
*  THE GUNS. h9_veh_aigunner <vehicle> <entity> <seat 1..>: a soldier at a gun of a seat's own (a door gun, the gunship's chin gun). He
*  fires at what he sees within the gun's arc: a door gun at men, buggies and aircraft, the chin gun at armour and buildings too while more
*  than half its rounds are left. A player who takes the seat has it at once. A bot in such a seat aims for himself (rcbot).
*  THE PODS. A bot pilot fires them himself; for a soldier who flies the vehicle does, when the nose is on a vehicle, a building or three
*  men together and nobody of his side is near. THE FLARES: any AI pilot drops one half a second after a missile is on its way to him.
***/
#pragma once

static cvar_t s_cvHeliPilot = {"h9_heli_pilot", "1", FCVAR_SERVER}; // 1: AI pilots fly; 0: they stay where they are

const float AIR_DOOR_REACH = 2500.0f, AIR_CHIN_REACH = 3500.0f; // an AI gunner's, as the bots' (rcbot)
const float AIR_POD_NEAR = 700.0f, AIR_POD_REACH = 3200.0f, AIR_POD_FRIEND = 340.0f;

// Degrees between two directions.
static float AirOff(const Vector& a, const Vector& b)
{
	const float both = a.Length() * b.Length();
	return both > 0 ? acosf(Clamp(DotProduct(a, b) / both, -1, 1)) / RAD : 180;
}

struct CH9FlySense : h9heli::FlySense
{
	CH9HeliWorld world;
	edict_t* self;
	explicit CH9FlySense(edict_t* e) : world(e), self(e) {}
	World& Ways() override { return world; }
	bool Wet(const V3& at) override
	{
		const int c = UTIL_PointContents(V(at));
		return c == CONTENTS_WATER || c == CONTENTS_SLIME || c == CONTENTS_LAVA;
	}
	bool Men(const V3& at, float reach) override
	{
		CBaseEntity* e = NULL;
		while ((e = UTIL_FindEntityInSphere(e, V(at) + Vector(0, 0, 36), reach)) != NULL)
			if ((e->IsPlayer() || (e->pev->flags & FL_MONSTER)) && e->IsAlive() && e->pev->solid != SOLID_NOT && !(e->pev->effects & EF_NODRAW))
				return true;
		return false;
	}
};

// Told where to fly (h9heli::FLY_*); `more` the radius it may land in, or circle at.
void CH9Vehicle::AirPilotGoTo(int mode, const Vector& goal, float arrive, float share, float more, bool attack)
{
	m_fly.state = m_pilot.state; // (stopped, or given to somebody else, since the last step)
	h9heli::FlyTo(m_fly, mode, W(goal), arrive, share, more, attack, m_air.b.grounded);
	m_pilot.state = m_fly.state;
	m_pilot.goal = m_fly.goal;
	m_pilot.arrive = m_fly.arrive;
	m_pilot.share = m_fly.share;
	UpdateFields();
	pev->nextthink = gpGlobals->time;
}

// The think's part while an AI flies: his keys for this think, stepped as a pilot's command is.
void CH9Vehicle::AirPilotDrive(float dt)
{
	m_nCmds = 0;
	m_flSilent = 0;
	if (m_fly.state != m_pilot.state)
		h9heli::FlyStop(m_fly, m_pilot.state); // held, or let go
	if (s_cvHeliPilot.value <= 0 && m_fly.state == PILOT_DRIVE)
		h9heli::FlyStop(m_fly, PILOT_HOLD);
	m_fly.ent = entindex();
	int pods[2];
	SeatWeapons(T(), Occupied(), DriverSeat(T()), pods);
	const bool rockets = pods[0] >= 0 && !m_heat.over && (m_iAmmo[pods[0]] > 0 || StCvar("st_veh_ammo", 1) == 0);
	CH9FlySense sense(edict());
	const int was = m_fly.state, stage = m_fly.stage;
	h9heli::FlyPilotStep(m_fly, h9heli::SpecOf(m_iType), AirEnv(), m_air.b, sense, rockets, dt);
	m_pilot.state = m_fly.state;
	m_pilot.left = m_fly.left;
	const h9heli::Input in = h9heli::InputOf(m_fly.buttons, h9heli::LookOfYaw(m_fly.look), true, !EngineOut());
	AirStep(0, dt, &in);
	if (m_bWreck)
		return;
	AfterStep(dt);
	AirFlares();
	if (s_cvPilotDebug.value > 0 && (was != m_fly.state || stage != m_fly.stage || (s_cvPilotDebug.value >= 2 && gpGlobals->time >= m_flPilotDebugAt)))
	{
		m_flPilotDebugAt = gpGlobals->time + 1.0f;
		PilotStatus();
	}
}

// A missile is on its way to it: an AI pilot drops a flare, half a second after he is warned. A lock nearly on: one too, while he has them all
// (st_ai_smoke), so that there is one left for the missile.
void CH9Vehicle::AirFlares()
{
	if (gpGlobals->time >= m_flMissileUntil)
	{
		m_flAirWarned = 0;
		if (gpGlobals->time < m_flLockUntil && !Smoked() && AiFlareOnLock(m_flLockShare, m_decoys) && AiMayDecoy())
			Decoy(NULL);
		return;
	}
	if (m_flAirWarned <= 0)
		m_flAirWarned = gpGlobals->time;
	if (gpGlobals->time < m_flAirWarned + 0.5f)
		return;
	if (Decoy(NULL))
		m_flAirWarned = gpGlobals->time + 1.5f; // not both at once: the next one if it still comes
}

void CH9Vehicle::AirPilotStatus()
{
	static const char* const states[6] = {"off", "flying", "arrived", "held", "stuck", "nowhere to land"};
	static const char* const stages[9] = {"on the ground", "climbs", "on the way", "looks for a landing place", "goes over it", "comes down", "circles", "attacks", "hovers"};
	const h9heli::FlyPilot& p = m_fly;
	const h9heli::Body& b = m_air.b;
	CBaseEntity* ai = AiDriver();
	g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh #%d %s at %.0f %.0f %.0f speed %.0f up %.0f: pilot %s (%s), %s, goal %.0f %.0f %.0f, %.0f left, hull %.0f, top %.0f, "
		"turned aside %d, runs %d\n", entindex(), T().title, b.origin.x, b.origin.y, b.origin.z, sqrtf(b.vel.x * b.vel.x + b.vel.y * b.vel.y), b.vel.z,
		states[m_pilot.state >= 0 && m_pilot.state < 6 ? m_pilot.state : 0], ai ? UTIL_VarArgs("AI driver #%d", ai->entindex()) : (Crew(DriverSeat(T())) ? "a player or bot" : "nobody"),
		stages[p.stage >= 0 && p.stage < 9 ? p.stage : 0], p.goal.x, p.goal.y, p.goal.z, p.left, m_h.hull, p.top, p.detours, p.runs));
}

// How high it is over what is under it; 0 on its skids.
float CH9Vehicle::AirHeight()
{
	if (m_air.b.grounded)
		return 0;
	if (gpGlobals->time >= m_flAirHeightAt || gpGlobals->time < m_flAirHeightAt - 1)
	{
		m_flAirHeightAt = gpGlobals->time + 0.1f;
		TraceResult tr;
		UTIL_TraceLine(pev->origin + Vector(0, 0, 8), pev->origin - Vector(0, 0, 8192), ignore_monsters, edict(), &tr);
		m_flAirHeight = Max(1, tr.fStartSolid ? 1 : (pev->origin.z - tr.vecEndPos.z));
	}
	return m_flAirHeight;
}

// ---- the soldiers at its guns ------------------------------------------------------------------------------------------------------------

// The AI soldier at a seat's own gun, else none: let go when he is dead, when a player took the seat, and with the wreck.
CBaseEntity* CH9Vehicle::AirMan(int seat)
{
	if (seat < 0 || seat >= MAX_VEH_SEATS)
		return NULL;
	CBaseEntity* p = m_hAirMen[seat];
	if (!p)
		return NULL;
	if (m_bWreck || p->IsPlayer() || Crew(seat))
	{
		m_hAirMen[seat] = NULL;
		return NULL;
	}
	if (p->pev->health <= 0 || p->pev->deadflag != DEAD_NO)
	{
		m_hAirMen[seat] = NULL;
		ManFalls(p, seat);
		return NULL;
	}
	return p;
}

// A soldier to the gun of a seat (0 on: the seat's index), or let go from wherever he has one (seat below 0). False: it is no such seat, or taken.
bool CH9Vehicle::SetAirMan(CBaseEntity* pEntity, int seat)
{
	if (seat < 0)
	{
		for (EHANDLE& h : m_hAirMen)
			if (!pEntity || (CBaseEntity*)h == pEntity)
				h = NULL;
		UpdateFields();
		return true;
	}
	if (!pEntity || m_bWreck || seat >= T().nSeats || seat >= MAX_VEH_SEATS || s_cvSoldierGun.value <= 0 || !SwivelOf(m_iType, seat) || T().seats[seat].weapon < 0 || Crew(seat) || AirMan(seat) ||
		pEntity->IsPlayer() || pEntity == AiDriver() || pEntity->pev->health <= 0)
		return false;
	m_hAirMen[seat] = pEntity;
	m_airGun[seat] = AirGun();
	PlaceCrew();
	UpdateFields();
	pev->nextthink = gpGlobals->time;
	return true;
}

// The best target for a gun at `eye`: the nearest within `reach` that `takes` has a use for, in sight, with nobody of its side in the line
// (or within `round` of it, for what bursts).
template <class F> CBaseEntity* CH9Vehicle::AirTarget(const Vector& eye, float reach, float round, const F& takes)
{
	const int side = (int)pev->team;
	if (!IsSide(side))
		return NULL;
	const int MOST = 40;
	CBaseEntity* could[MOST];
	float scores[MOST];
	V3 friends[MOST];
	int nCould = 0, nFriends = 0;
	CBaseEntity* e = NULL;
	while ((e = UTIL_FindEntityInSphere(e, eye, reach)) != NULL)
	{
		if (e == this || e->pev->takedamage == DAMAGE_NO || e->pev->health <= 0 || (e->pev->effects & EF_NODRAW))
			continue;
		const char* cls = STRING(e->pev->classname);
		const int team = (int)e->pev->team;
		const bool man = e->IsPlayer() || (e->pev->flags & FL_MONSTER);
		if (team == side)
		{
			if ((man || VehicleOf(e) || !strcmp(cls, "st_building")) && nFriends < MOST && (!man || e->IsAlive()))
				friends[nFriends++] = W((e->pev->absmin + e->pev->absmax) * 0.5f);
			continue;
		}
		int kind;
		if (man)
		{
			if (!e->IsAlive() || (!IsFoe(side, team) && (e->IsPlayer() || team != 99)))
				continue;
			kind = GUN_INFANTRY;
		}
		else if (!IsFoe(side, team))
			continue;
		else if (VehicleOf(e))
		{
			if (e->pev->iuser3 || ((int)e->pev->vuser2.y & 32)) // a wreck; one in its own smoke
				continue;
			kind = GUN_VEHICLE;
		}
		else if (!strcmp(cls, "st_building") || !strcmp(cls, "turret"))
			kind = GUN_BUILDING;
		else
			continue;
		const Vector at = (e->pev->absmin + e->pev->absmax) * 0.5f;
		const float dist = (at - eye).Length();
		if (nCould >= MOST || !takes(e, kind, at) || !SightReach(SightOf(AiSight(), kind == GUN_INFANTRY), dist) || SmokeHides(eye, at))
			continue;
		TraceResult tr;
		UTIL_TraceLine(eye, at, dont_ignore_monsters, edict(), &tr);
		if (tr.flFraction < 1.0f && tr.pHit != e->edict())
			continue;
		could[nCould] = e;
		scores[nCould++] = dist;
	}
	for (int left = nCould; left > 0; left--)
	{
		int best = -1;
		for (int i = 0; i < nCould; i++)
			if (could[i] && (best < 0 || scores[i] < scores[best]))
				best = i;
		const V3 at = W((could[best]->pev->absmin + could[best]->pev->absmax) * 0.5f);
		bool clear = true;
		for (int i = 0; i < nFriends && clear; i++)
			clear = !FriendInLine(W(eye), at, friends[i]) && !(round > 0 && FriendInBlast(at, friends[i], round));
		if (clear)
			return could[best];
		could[best] = NULL;
	}
	return NULL;
}

// The soldiers' guns for this think: each looks for a target in his gun's arc, lays it and fires.
void CH9Vehicle::AirGuns(float dt)
{
	const Type& t = T();
	for (int i = 0; i < t.nSeats && i < MAX_VEH_SEATS; i++)
	{
		CBaseEntity* pMan = AirMan(i);
		const Swivel* w = pMan ? SwivelOf(m_iType, i) : NULL;
		if (!w)
			continue;
		AirGun& g = m_airGun[i];
		const Seat& s = t.seats[i];
		const Vector pivot = World(SwivelAt(t, *w, w->pivot, m_sw[i], m_tu.yaw));
		if (gpGlobals->time >= g.scanAt)
		{
			g.scanAt = gpGlobals->time + GUN_LOOK;
			const bool chin = w->face == 0;
			const bool plenty = m_iAmmo[s.weapon] * 2 > t.weapons[s.weapon].ammo;
			g.target = AirTarget(pivot, chin ? AIR_CHIN_REACH : AIR_DOOR_REACH, 0, [&](CBaseEntity* e, int kind, const Vector& at)
			{
				const int type = kind == GUN_VEHICLE ? e->pev->iuser1 : 0;
				if (kind != GUN_INFANTRY && type != TYPE_BUGGY && type != TYPE_HELI && type != TYPE_VTOL && !(chin && plenty))
					return false;
				const V3 dir = LocalDir(at - pivot);
				float yaw, pitch;
				DirAngles(dir, yaw, pitch);
				const Turret can = SwivelWant(*w, s, dir, m_tu.yaw);
				return fabsf(Wrap180(yaw - w->face - can.yaw)) < 2 && fabsf(pitch - can.pitch) < 2;
			});
		}
		CBaseEntity* e = g.target;
		if (!e || e->pev->health <= 0)
		{
			g.laid = 0;
			SwivelStep(*w, m_sw[i], Turret(), dt); // back to rest
			continue;
		}
		Vector at = (e->pev->absmin + e->pev->absmax) * 0.5f;
		if (t.weapons[s.weapon].kind == WPN_CANNON) // a shell takes its time and falls: where he will be then, and over it
		{
			const float time = (at - pivot).Length() / Max(t.weapons[s.weapon].speed, 1);
			CH9Vehicle* v = VehicleOf(e) ? static_cast<CH9Vehicle*>(e) : NULL;
			at = at + (v ? v->Velocity() : e->pev->velocity) * time + Vector(0, 0, 0.5f * GRAVITY * t.weapons[s.weapon].gravity * time * time);
		}
		const Turret want = SwivelWant(*w, s, LocalDir(at - pivot), m_tu.yaw);
		SwivelStep(*w, m_sw[i], want, dt);
		const float dist = (at - pivot).Length(), blur = SightBlur(AiSightOf(e), dist);
		const float err = AirOff(WorldDir(SwivelDir(*w, m_sw[i], m_tu.yaw)), at - pivot);
		g.laid = err < 5 ? g.laid + dt : 0;
		if (!SightReach(AiSightOf(e), dist) || !GunnerFires(err, g.laid, false, dist, blur))
			continue;
		m_flWild = blur * 1.5f; // from a machine that moves
		Fire(i, s.weapon, NULL);
		m_flWild = 1;
	}
	AirPods();
}

// The gunship's pods for a soldier who flies it: when the nose is on something worth them.
void CH9Vehicle::AirPods()
{
	const Type& t = T();
	const int seat = DriverSeat(t);
	if ((m_iType != TYPE_GUNSHIP && m_iType != TYPE_VTOL) || !AiDriver() || Crew(seat) || m_air.b.grounded || gpGlobals->time < m_flAirPodAt)
		return;
	int w[2];
	SeatWeapons(t, Occupied(), seat, w);
	if (w[0] < 0 || t.weapons[w[0]].kind != WPN_CANNON || gpGlobals->time < m_flNextFire[w[0]])
		return;
	m_flAirPodAt = gpGlobals->time + 0.25f;
	const Seat& s = t.seats[seat];
	const Weapon& gun = t.weapons[w[0]];
	const Vector from = World(Mounted(t, gun.on, gun.muzzle, m_tu.yaw, m_tu.pitch));
	// the way a rocket has to leave to come down on it: its own speed on top of the machine's, and its fall
	auto lay = [&](const Vector& at)
	{
		const float dist = (at - from).Length(), time = dist / Max(gun.speed, 1);
		return ((at - from) * (1 / time) - Velocity() + Vector(0, 0, 0.5f * GRAVITY * gun.gravity * time)).Normalize();
	};
	auto bears = [&](const Vector& at)
	{
		float yaw, pitch;
		DirAngles(LocalDir(lay(at)), yaw, pitch);
		return fabsf(Wrap180(yaw)) < s.yawMax && pitch > s.pitchMin && pitch < s.pitchMax;
	};
	CBaseEntity* e = AirTarget(from, AIR_POD_REACH, AIR_POD_FRIEND, [&](CBaseEntity* p, int kind, const Vector& at)
	{
		if ((at - from).Length() < AIR_POD_NEAR || !bears(at))
			return false;
		if (kind != GUN_INFANTRY)
			return !(kind == GUN_VEHICLE && p->pev->fuser4 > 60 && (p->pev->iuser1 == TYPE_HELI || p->pev->iuser1 == TYPE_GUNSHIP || p->pev->iuser1 == TYPE_VTOL)); // not at one in the air
		int near = 0;
		CBaseEntity* o = NULL;
		while ((o = UTIL_FindEntityInSphere(o, at, 200)) != NULL)
			if ((o->IsPlayer() || (o->pev->flags & FL_MONSTER)) && o->IsAlive() && IsFoe((int)pev->team, (int)o->pev->team))
				near++;
		return near >= 3;
	});
	if (!e)
		return;
	m_vecAirPod = lay((e->pev->absmin + e->pev->absmax) * 0.5f);
	Fire(seat, w[0], NULL);
}

static void H9Heli_AiInit() { CVAR_REGISTER(&s_cvHeliPilot); }
