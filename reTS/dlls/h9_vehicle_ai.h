/***
*  h9_vehicle_ai.h -- the AI at the wheel of a Strategy vehicle, on the server (docs/STRATEGY.txt 8.10.10; mp.dll change 95).
*
*  Included once, by h9_vehicle.cpp, after its own commands' helpers: these are CH9Vehicle's members for the AI's driving and its
*  server commands. The driving itself is h9_vehicle_drive.h's (no engine; dlls/tests/vehicle_drive_test.cpp drives it on a made-up map).
*
*  WHO DRIVES. The pilot drives while an AI sits at the wheel: a bot (a fake client) in the driver's seat, or an AI DRIVER, an entity
*  that is no player (Strategy's msscript soldier, whom msscript hides and holds: msscript_soldier_order <soldier> board <vehicle>),
*  set with h9_veh_aidriver. An AI driver takes the driver's seat: nobody else is seated there while it is (its bit is in pev iuser2,
*  euser1 stays the players' alone), and it rides at the seat (its origin is kept there, for the PVS and the plugins). A bot that takes
*  the driver's seat starts held (it stands, braked); a human who does turns the pilot off: his own keys drive. While the pilot drives a
*  bot's own commands step nothing.
*  THE STEP. The pilot's keys go through the very step a human driver's commands take (DriveStep), once a think (0.02 s), so an AI
*  vehicle crushes, rams, climbs and is stopped by walls exactly as a driven one is; deployed, it stands.
*  THE WAY. A goal (h9_veh_pilot <vehicle> go <x> <y> <z>) is reached over the map's drive net: maps/<map>_drive.txt where the map has
*  one (export-map writes Rustwater's), else msscript's net for the map (addons/msscript/mutants/<map>.txt), else straight; the net is
*  read once a map, at its first use. One way is worked out a server frame at the most (a second waits for the next think). A pilot
*  that stalls backs off, puts side points round what is in its way, asks for a new way twice, and then stands STUCK.
*  WHAT THE PLUGINS SEE: pev vuser4 = (the pilot's state, the AI driver's entity index or 0, the way left), vuser3 = its goal. States:
*  0 off, 1 driving, 2 arrived, 3 held, 4 stuck, 5 no way.
*  COMMANDS:
*    h9_veh_pilot <vehicle> go <x> <y> <z> [arrive] [speed share]   drive there (arrive: how near is there, default 160; the share of
*                                                                  its top speed, 0.1 to 1); refused with no AI at the wheel
*    h9_veh_pilot <vehicle> land | circle ...                       a helicopter's or gunship's (h9_heli_ai.h)
*    h9_veh_pilot <vehicle> stop | off | status                     stand braked / the driver's own keys / say where it is
*    h9_veh_aidriver <vehicle> <entity|0>                           an entity that is no player at the wheel (0: none); refused while
*                                                                  a player has the seat or h9_veh_driver keeps it for someone
*  THE AI GUNNER (h9_veh_ai_gunner 1): a vehicle with an AI at its wheel whose turret nobody lays (no gunner, or a tank's empty gunner's
*  seat with a soldier driving) lays and fires the turret itself at the other side's men, soldiers, vehicles and buildings it sees
*  (GunnerScore: the cannon for vehicles and buildings, an MG for infantry); an AI-driven artillery piece that stands with a mark of
*  its side deploys and fires on it. A bot in the gunner's seat does its own (rcbot CHANGE 31); a human gunner always does his.
*  h9_veh_pilot_debug 1 draws each AI vehicle's way for everyone (a line a stretch, once a second) and 2 also says where each is in the
*  server's console once a second.
***/

static cvar_t s_cvPilotDebug = {"h9_veh_pilot_debug", "0", 0};
static cvar_t s_cvSoldierGun = {"h9_veh_soldier_gun", "1", 0}; // 1: h9_veh_aigunner may put an AI soldier at a turret's gun; 0: nobody
static cvar_t s_cvAiGun = {"h9_veh_ai_gunner", "1", 0}; // 1: a turret nobody lays, with an AI at the wheel, is laid and fired by the vehicle

// ---- the map's net ---------------------------------------------------------------------------------------------------------------------

static DriveNet s_net;
static char s_netMap[64] = "";
static float s_lastPlan = -1; // the server time the last way was worked out (one a frame)

// The net of this map, read at its first use on the map.
static const DriveNet& NetOfMap()
{
	const char* map = STRING(gpGlobals->mapname);
	if (strcmp(map, s_netMap) == 0)
		return s_net;
	strncpy(s_netMap, map, sizeof(s_netMap) - 1);
	s_netMap[sizeof(s_netMap) - 1] = 0;
	s_net.Clear();
	char first[128], second[128];
	snprintf(first, sizeof(first), "maps/%s_drive.txt", map);
	snprintf(second, sizeof(second), "addons/msscript/mutants/%s.txt", map);
	const char* tries[2] = {first, second};
	for (const char* name : tries)
	{
		int size = 0;
		byte* data = LOAD_FILE_FOR_ME((char*)name, &size);
		if (!data)
			continue;
		const bool ok = s_net.Parse((const char*)data, size);
		FREE_FILE(data);
		if (ok)
		{
			ALERT(at_console, "h9_veh: the AI drives %s over %s (%d points)\n", map, name, s_net.Count());
			return s_net;
		}
	}
	ALERT(at_console, "h9_veh: %s has no drive net (maps/%s_drive.txt) nor msscript's: the AI drives straight\n", map, map);
	return s_net;
}

// ---- what the pilot asks of the map: the engine's traces ------------------------------------------------------------------------------

struct CH9VehSense : Sense
{
	edict_t* self;
	explicit CH9VehSense(edict_t* e) : self(e) {}
	bool Floor(float x, float y, float top, float bottom, float& z) override
	{
		TraceResult tr;
		UTIL_TraceLine(Vector(x, y, top), Vector(x, y, bottom), ignore_monsters, self, &tr);
		if (tr.fStartSolid || tr.fAllSolid || tr.flFraction >= 1.0f)
			return false;
		z = tr.vecEndPos.z;
		return true;
	}
	bool Wet(const V3& at) override
	{
		const int c = UTIL_PointContents(Vector(at.x, at.y, at.z));
		return c == CONTENTS_WATER || c == CONTENTS_SLIME || c == CONTENTS_LAVA;
	}
	float Free(const V3& from, const V3& to) override
	{
		TraceResult tr;
		UTIL_TraceLine(Vector(from.x, from.y, from.z), Vector(to.x, to.y, to.z), ignore_monsters, self, &tr);
		return tr.fStartSolid || tr.fAllSolid ? 0.0f : tr.flFraction;
	}
	// the traffic (h9_vehicle_drive.h PilotTraffic; mp.dll change 141): the vehicles and wrecks from h9_vehicle.cpp's list, and its
	// own side's men on foot near it as small boxes; no trace
	int Vehicles(const V3& at, float reach, Other* out, int max) override { return TrafficNear(CBaseEntity::Instance(self), at, reach, out, max); }
};

// ---- the members -------------------------------------------------------------------------------------------------------------------------

// The AI driver: a living entity that is no player, else none (and it is let go).
CBaseEntity* CH9Vehicle::AiDriver()
{
	CBaseEntity* p = m_hAiDriver;
	if (!p)
		return NULL;
	if (p->IsPlayer() || p->pev->health <= 0 || p->pev->deadflag != DEAD_NO || m_bWreck)
	{
		m_hAiDriver = NULL;
		return NULL;
	}
	return p;
}

// The AI soldier at the turret's gun (h9_veh_aigunner), else none. He is let go when he is dead (his body falls out beside it), when a player
// took the seat, and with the wreck. A player never waits for him: the seat counts as free for every player (SeatsTaken).
CBaseEntity* CH9Vehicle::AiMan()
{
	CBaseEntity* p = m_hAiMan;
	if (!p)
		return NULL;
	const int seat = GunSeat(T());
	if (m_bWreck || seat < 0 || p->IsPlayer() || Crew(seat))
	{
		m_hAiMan = NULL;
		return NULL;
	}
	if (p->pev->health <= 0 || p->pev->deadflag != DEAD_NO)
	{
		m_hAiMan = NULL;
		ManFalls(p, seat);
		return NULL;
	}
	return p;
}

// Shot at the gun: his body, hidden till now, falls beside the vehicle from as high as he sat.
void CH9Vehicle::ManFalls(CBaseEntity* pMan, int seat)
{
	Vector spot;
	if (!ExitSpot(seat, spot, NULL))
		spot = pev->origin + Vector(0, 0, T().height + 38);
	TraceResult tr;
	UTIL_TraceHull(spot, spot + Vector(0, 0, T().height * 0.6f), dont_ignore_monsters, human_hull, edict(), &tr);
	if (!tr.fStartSolid && !tr.fAllSolid)
		spot = tr.vecEndPos;
	Vector out = spot - pev->origin;
	out.z = 0;
	pMan->pev->effects &= ~EF_NODRAW;
	pMan->pev->movetype = MOVETYPE_TOSS;
	pMan->pev->velocity = out.Normalize() * RANDOM_FLOAT(60, 110) + Velocity() * 0.5f;
	UTIL_SetOrigin(pMan->pev, spot);
}

bool CH9Vehicle::SetAiMan(CBaseEntity* pEntity)
{
	const int seat = GunSeat(T());
	if (!pEntity)
	{
		m_hAiMan = NULL;
		UpdateFields();
		return true;
	}
	if (m_bWreck || seat < 0 || s_cvSoldierGun.value <= 0 || pEntity->IsPlayer() || Crew(seat) || AiMan() || pEntity == AiDriver() || pEntity->pev->health <= 0)
		return false;
	m_hAiMan = pEntity;
	m_hAiTarget = NULL;
	m_flAiLaid = 0;
	PlaceCrew();
	UpdateFields();
	pev->nextthink = gpGlobals->time;
	return true;
}

// The seats no player may have: Occupied() without the soldier at the gun, who gives it up to any of them.
unsigned CH9Vehicle::SeatsTaken()
{
	unsigned soldiers = AiMan() ? 1u << GunSeat(T()) : 0u;
	for (int i = 0; i < MAX_VEH_SEATS && IsAir(); i++)
		if (AirMan(i))
			soldiers |= 1u << i;
	return Occupied() & ~soldiers;
}

// Who rides in a seat: its player, or the soldier at the gun.
CBaseEntity* CH9Vehicle::RiderAt(int seat)
{
	CBasePlayer* p = Crew(seat);
	if (p)
		return p;
	if (IsAir())
		return AirMan(seat);
	return seat >= 0 && seat == GunSeat(T()) ? AiMan() : NULL;
}

// An AI at the wheel: a bot in the driver's seat, or the AI driver.
bool CH9Vehicle::AiAtWheel()
{
	CBasePlayer* p = Crew(DriverSeat(T()));
	if (p)
		return (p->pev->flags & FL_FAKECLIENT) != 0;
	return AiDriver() != NULL;
}

// st_ai_smoke 1 (0: only the flares against a missile, as before), and nobody but AI at the wheel and the guns: a person's charges are his own.
bool CH9Vehicle::AiMayDecoy()
{
	if (StCvar("st_ai_smoke", 1) == 0)
		return false;
	for (int i = 0; i < T().nSeats && i < MAX_VEH_SEATS; i++)
	{
		CBasePlayer* p = Crew(i);
		if (p && !(p->pev->flags & FL_FAKECLIENT) && T().seats[i].role != ROLE_PASSENGER)
			return false;
	}
	return true;
}

// An AI at the wheel of a ground vehicle that was hit hard and drives off: its smoke, if its design has any left (mp.dll change 160).
void CH9Vehicle::AiSmoke()
{
	const float now = gpGlobals->time;
	if (m_decoys.have <= 0 || m_aiHurt.share < AI_HURT_SHARE || now > m_aiHurt.at + AI_HURT_TIME || Smoked() || now < m_flAiSmokeAt)
		return;
	const Vector way = Velocity();
	const float a = way.Length2D(), b = m_vecHurtFrom.Length2D();
	const float away = a > 1 && b > 0.01f ? -(way.x * m_vecHurtFrom.x + way.y * m_vecHurtFrom.y) / (a * b) : 0;
	if (AiSmokes(m_aiHurt, now, m_h.hull / (m_h.hullMax > 0 ? m_h.hullMax : 1), m_pilot.state == PILOT_DRIVE && fabsf(m_mo.speed) > CRAWL, away) && AiMayDecoy() &&
		Decoy(NULL))
		m_flAiSmokeAt = now + AI_SMOKE_GAP;
}

// The pilot drives (or holds) now.
bool CH9Vehicle::PilotOn()
{
	if (m_pilot.state == PILOT_OFF)
		return false;
	if (!AiAtWheel())
	{
		CBasePlayer* p = Crew(DriverSeat(T()));
		if (p) // a human took the wheel: his keys drive
			PilotStop(m_pilot, PILOT_OFF);
		return false;
	}
	return true;
}

bool CH9Vehicle::SetAiDriver(CBaseEntity* pEntity)
{
	const int seat = DriverSeat(T());
	if (!pEntity)
	{
		m_hAiDriver = NULL;
		if (!Crew(seat))
			PilotStop(m_pilot, PILOT_OFF);
		UpdateFields();
		return true;
	}
	if (m_bWreck || seat < 0 || pEntity->IsPlayer() || Crew(seat) || pev->iuser4 != 0 || pEntity->pev->health <= 0)
		return false;
	m_hAiDriver = pEntity;
	PilotStop(m_pilot, PILOT_HOLD);
	PlaceCrew();
	UpdateFields();
	pev->nextthink = gpGlobals->time;
	return true;
}

// A way to the goal from where it stands now (the pilot asks again when it stalls: then the net's points round where it could not go
// are left out of every pilot's ways for PILOT_BAD_TIME, the new crater, wreck or building no net knew of).
#define PILOT_BAD_RADIUS 320.0f
#define PILOT_BAD_TIME 120.0f
void CH9Vehicle::PilotPlan(const V3& goal, float arrive, float share, bool again)
{
	const DriveNet& net = NetOfMap();
	if (again && !m_pilot.wedged) // a vehicle in its way is no crater: the net stays as it is (mp.dll change 141)
		net.MarkBad(m_pilot.stallAt, PILOT_BAD_RADIUS, gpGlobals->time + PILOT_BAD_TIME);
	V3 way[MAX_WAY];
	const int team = (int)pev->team;
	if (again && m_pilot.metEnt)
		PilotMet(m_pilot.metEnt, team);
	BuildingsOnNet(net); // round what stands there now (mp.dll change 151)
	const int n = PlanWay(net, W(pev->origin), goal, way, MAX_WAY, 600.0f, gpGlobals->time, IsSide(team) ? 1u << team : 0u, PILOT_ROUND);
	s_lastPlan = gpGlobals->time;
	if (again)
		PilotReplanned(m_pilot, way, n);
	else
	{
		m_pilot.replans = 0;
		PilotGo(m_pilot, way, n, goal, arrive, share);
	}
}

void CH9Vehicle::PilotGoTo(const Vector& goal, float arrive, float share)
{
	if (IsAir())
	{
		AirPilotGoTo(h9heli::FLY_GO, goal, arrive, share, 0, false);
		return;
	}
	if (m_bDeployed && SlowDeploy(T()))
		Deploy(false); // the artillery packs up before it drives
	// told again what it is doing: it goes on, and its tries count on (an order given again and again never let it find that it is stuck)
	if (m_pilot.state == PILOT_DRIVE && Dist2D(m_pilot.goal, W(goal)) < 96.0f && fabsf(m_pilot.goal.z - goal.z) < 96.0f)
	{
		m_pilot.arrive = arrive > 32 ? arrive : PILOT_ARRIVE;
		m_pilot.share = Clamp(share, 0.1f, 1.0f);
		return;
	}
	PilotPlan(W(goal), arrive, share, false);
	UpdateFields();
	pev->nextthink = gpGlobals->time;
}

void CH9Vehicle::PilotSet(int state)
{
	PilotStop(m_pilot, state);
	UpdateFields();
}

// Its side has got to know of a mine since it was given its way (one of its people saw it), and it lies on what is left of it: a new way.
void CH9Vehicle::PilotMines()
{
	const int team = (int)pev->team;
	if (s_mineSum == m_uMineSum || s_lastPlan == gpGlobals->time || m_pilot.state != PILOT_DRIVE)
		return;
	m_uMineSum = s_mineSum;
	for (int i = 0; i < s_nMines && IsSide(team); i++)
	{
		if (!(s_mines[i].sides & (1u << team)))
			continue;
		for (int k = m_pilot.at > 0 ? m_pilot.at : 1; k < m_pilot.n; k++)
			if (LineMeets(s_mines[i].o, k == m_pilot.at ? W(pev->origin) : m_pilot.way[k - 1], m_pilot.way[k], PILOT_ROUND))
			{
				PilotPlan(m_pilot.goal, m_pilot.arrive, m_pilot.share, false);
				return;
			}
	}
}

static float AiSight();
static bool SmokeHides(const Vector& from, const Vector& to);
// AN ENEMY SENTRY BY ITS WAY (st_ai_crush 1 and st_sentry_crush 1; mp.dll change 163). Every 0.4 seconds a tank's pilot on his way looks at the enemy
// sentries near: one that is in sight from the turret (the haze and smoke counted), when the cannon is busy with a vehicle, empty, or loaded later than
// the tracks are there. Not over a mine his side knows, not into the reach of a gun that hurts a tank and that he is out of now, not where something
// stands or the floor breaks off between. Then his way goes over it (h9_vehicle_drive.h PilotMayOver, PilotOver).
void CH9Vehicle::PilotCrush()
{
	const int team = (int)pev->team;
	const float now = gpGlobals->time;
	if (now < m_flCrushLook && m_flCrushLook < now + 7.0f)
		return;
	m_flCrushLook = now + 0.4f;
	if (T().mass < CRUSH_HEAVY || T().indirect || m_pilot.state != PILOT_DRIVE || !IsSide(team))
		return;
	ListStatics();
	int w[2];
	if (s_nSentries <= 0 || TurretWeapons(T(), w) <= 0 || T().weapons[w[0]].kind != WPN_CANNON || StCvar("st_ai_crush", 0) == 0)
		return;
	CBaseEntity* pTarget = m_hAiTarget;
	const bool busy = pTarget && VehicleOf(pTarget);
	const bool empty = StCvar("st_veh_ammo", 1) != 0 && m_iAmmo[w[0]] <= 0;
	const Body body = GetBody();
	for (int i = 0; i < s_nSentries; i++)
	{
		edict_t* e = INDEXENT(s_sentries[i]);
		if (!e || (e->v.origin - pev->origin).Length2D() > OVER_FAR || !RunsOver(team, e))
			continue;
		const V3 at = Make(e->v.origin.x, e->v.origin.y, e->v.origin.z + e->v.mins.z);
		V3 through;
		if (!PilotMayOver(m_pilot, T(), body, at, through))
			continue;
		if (!busy && !empty && m_flNextFire[w[0]] - now < Dist2D(body.origin, at) / Max(m_mo.speed, 120.0f))
			continue; // the shell is there first
		// in sight
		const Vector eye = World(TurnYaw(T().gunPivot, T().turretPivot, m_tu.yaw)), mid = (e->v.absmin + e->v.absmax) * 0.5f;
		TraceResult tr;
		UTIL_TraceLine(eye, mid, ignore_monsters, edict(), &tr);
		if ((tr.flFraction < 1.0f && tr.pHit != e) || !SightReach(SightOf(AiSight(), false), (mid - eye).Length()) || SmokeHides(eye, mid))
			continue;
		// the way there: floor, nothing in it, no known mine, no gun's reach
		const float side = T().width * 0.5f;
		bool clear = true;
		for (int k = 0; k < s_nMines && clear; k++)
			clear = !(s_mines[k].sides & (1u << team)) || !LineMeets(s_mines[k].o, body.origin, through, PILOT_ROUND);
		for (int k = 0; k < s_nStatics && clear; k++)
			clear = s_statics[k].height < 34.0f || !LineMeets(s_statics[k], body.origin, through, side + 8.0f);
		for (int k = 0; k < s_nGuns && clear; k++)
		{
			const edict_t* g = INDEXENT(s_guns[k]);
			if (!g || g->free || !IsFoe(team, g->v.team) || g->v.takedamage == DAMAGE_NO)
				continue;
			const bool mg = g->v.iuser1 == H9VEH_KIND_TOWER;
			if (mg && StCvar("st_tower_armour", 0) == 0)
				continue;
			const float reach = StCvar(mg ? "st_tower_range" : "st_atgun_range", mg ? 1500.0f : 3000.0f);
			clear = Dist2D(W(g->v.origin), through) > reach || Dist2D(W(g->v.origin), body.origin) <= reach;
		}
		CH9VehSense sense(edict());
		const V3 dir = Mul(Sub(at, body.origin), 1.0f / Max(Dist2D(body.origin, at), 1.0f));
		for (int k = -1; k <= 1 && clear; k++)
		{
			const V3 off = Make(-dir.y * side * 0.9f * k, dir.x * side * 0.9f * k, T().height * 0.5f);
			clear = sense.Free(Add(body.origin, off), Add(through, off)) >= 1.0f;
		}
		for (int k = 1; k <= 4 && clear; k++)
		{
			const V3 p = Add(body.origin, Mul(Sub(through, body.origin), k * 0.25f));
			float z = 0;
			clear = sense.Floor(p.x, p.y, p.z + 64.0f, p.z - 96.0f, z) && !sense.Wet(Make(p.x, p.y, z + 10.0f));
		}
		if (!clear)
			continue;
		PilotOver(m_pilot, body, through);
		m_flCrushLook = now + 6.0f;
		if (s_cvPilotDebug.value > 0)
			g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh #%d: drives over the sentry #%d\n", entindex(), s_sentries[i]));
		return;
	}
}

// The think's part while the pilot drives: its keys for this think, stepped as a driver's command is.
void CH9Vehicle::PilotDrive(float dt)
{
	DriverNow();
	if (IsAir())
	{
		AirPilotDrive(dt); // he flies (h9_heli_ai.h)
		return;
	}
	m_nCmds = 0;
	m_flSilent = 0;
	if (m_pilot.wantPlan && m_pilot.state == PILOT_DRIVE && s_lastPlan != gpGlobals->time)
		PilotPlan(m_pilot.goal, m_pilot.arrive, m_pilot.share, true);
	PilotMines();
	PilotCrush();
	CH9VehSense sense(edict());
	m_pilot.ent = entindex(); // who it is, for the traffic's order of way (mp.dll change 141)
	m_pilot.side = (int)pev->team;
	const int buttons = PilotStep(m_pilot, T(), m_flTop, GetBody(), &sense, dt);
	StepBody(PilotInputOf(buttons, m_bDeployed, m_iTracks), dt);
	if (m_bWreck)
		return;
	AfterStep(dt);
	AiSmoke();
	if (s_cvPilotDebug.value > 0 && gpGlobals->time >= m_flPilotDebugAt)
	{
		m_flPilotDebugAt = gpGlobals->time + 1.0f;
		PilotDebug();
	}
}

// h9_veh_pilot_debug: the way as lines for everyone (a second each), and with 2 a line in the console.
void CH9Vehicle::PilotDebug()
{
	const Pilot& p = m_pilot;
	if (p.state == PILOT_DRIVE)
	{
		Vector from = pev->origin + Vector(0, 0, 24);
		for (int i = p.at; i < p.n && i < p.at + 24; i++)
		{
			const Vector to = V(p.way[i]) + Vector(0, 0, 24);
			MESSAGE_BEGIN(MSG_BROADCAST, SVC_TEMPENTITY);
			WRITE_BYTE(TE_LINE);
			WRITE_COORD(from.x);
			WRITE_COORD(from.y);
			WRITE_COORD(from.z);
			WRITE_COORD(to.x);
			WRITE_COORD(to.y);
			WRITE_COORD(to.z);
			WRITE_SHORT(11); // tenths of a second
			WRITE_BYTE(i == p.at ? 255 : 40);
			WRITE_BYTE(i == p.at ? 200 : 220);
			WRITE_BYTE(40);
			MESSAGE_END();
			from = to;
		}
	}
	if (s_cvPilotDebug.value >= 2)
		PilotStatus();
}

void CH9Vehicle::PilotStatus()
{
	if (IsAir())
	{
		AirPilotStatus();
		return;
	}
	static const char* const states[6] = {"off", "driving", "arrived", "held", "stuck", "no way"};
	const Pilot& p = m_pilot;
	CBaseEntity* ai = AiDriver();
	CBasePlayer* bot = Crew(DriverSeat(T()));
	char who[40], ahead[32]; // UTIL_VarArgs has one buffer: a call within a call wrote over the line
	snprintf(who, sizeof(who), ai ? "AI driver #%d" : (bot ? "a bot" : "nobody AI"), ai ? ai->entindex() : 0);
	snprintf(ahead, sizeof(ahead), p.trouble < 1e8f ? "%.0f ahead" : "none", p.trouble);
	g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh #%d %s at %.0f %.0f %.0f speed %.0f: pilot %s (%s), goal %.0f %.0f %.0f, way %d/%d, %.0f left, "
		"trouble %s, backs %d, new ways %d, side points %d\n", entindex(), T().title, pev->origin.x, pev->origin.y, pev->origin.z, m_mo.speed,
		states[p.state >= 0 && p.state < 6 ? p.state : 0], who,
		p.goal.x, p.goal.y, p.goal.z, p.at, p.n, p.left, ahead, p.backs, p.replans,
		p.detours));
}

// ---- the AI gunner: a turret nobody lays, with an AI at the wheel or an AI soldier at its gun (h9_veh_aigunner), is laid and fired by the
// vehicle itself -----------------------------------------------------------------------------------------------------------------------
// (h9_vehicle_drive.h GunnerScore, GunnerFires). The targets: the other side's living players and msscript soldiers and neutral
// defenders (team 99) it sees from the gun, its standing vehicles and its buildings and turrets; not what is hidden (a crew).
// It takes no target with a man of its own side in the line, or near where the cannon's shell would land.
// The artillery lays on the side's first mark once deployed (an AI-driven piece deploys by itself once it stands with a mark).

bool CH9Vehicle::AiGunner()
{
	if (m_bWreck || s_cvAiGun.value <= 0 || (!AiMan() && !AiAtWheel()))
		return false;
	const int seat = TurretSeat(T(), Occupied());
	return seat < 0 || !Crew(seat);
}

// How far an AI may see now (h9_ai_sight, h9_weather.sma); 0 no limit, also without that plugin.
static float AiSight()
{
	static cvar_t* s_cv = NULL;
	static float s_looked = -1;
	if (!s_cv && (s_looked < 0 || gpGlobals->time < s_looked || gpGlobals->time > s_looked + 5))
	{
		s_looked = gpGlobals->time;
		s_cv = CVAR_GET_POINTER("h9_ai_sight");
	}
	return s_cv ? s_cv->value : 0;
}

// The same for what it looks at: a man, or something larger.
static float AiSightOf(CBaseEntity* e) { return SightOf(AiSight(), e->IsPlayer() || (e->pev->flags & FL_MONSTER) != 0); }

// Whether a ground vehicle's smoke hides `to` from `from` (a helicopter's flares hide nothing).
static bool SmokeHides(const Vector& from, const Vector& to)
{
	for (int i = 0; i < s_nVehList; i++)
	{
		CH9Vehicle* v = static_cast<CH9Vehicle*>((CBaseEntity*)s_vehList[i]);
		if (v && !v->IsWreck() && v->Smoked() && v->T().drive != DRIVE_AIR &&
			SmokeBetween(W(from), W(to), W(v->pev->origin + Vector(0, 0, v->T().height * 0.5f)), v->T().length * 0.5f + SMOKE_ROUND))
			return true;
	}
	return false;
}

// Every GUN_LOOK: the best target in sight, or none.
void CH9Vehicle::AiGunScan()
{
	m_hAiTarget = NULL;
	const int side = (int)pev->team;
	int w[2];
	const int nw = TurretWeapons(T(), w);
	if (!IsSide(side) || nw <= 0)
		return;
	const bool cannon = T().weapons[w[0]].kind == WPN_CANNON;
	const Vector eye = World(TurnYaw(T().gunPivot, T().turretPivot, m_tu.yaw));
	const float menReach = StCvar("st_veh_ai_men_reach", 2000);
	// what it could take, and its own side's men on foot (friends), sorted out below
	const int MOST = 48;
	CBaseEntity* could[MOST];
	float scores[MOST];
	V3 friends[MOST];
	int nCould = 0, nFriends = 0;
	CBaseEntity* e = NULL;
	while ((e = UTIL_FindEntityInSphere(e, eye, cannon ? GUN_CANNON_REACH : GUN_MG_REACH)) != NULL)
	{
		if (e == this || e->pev->takedamage == DAMAGE_NO || e->pev->health <= 0 || (e->pev->effects & EF_NODRAW))
			continue;
		const char* cls = STRING(e->pev->classname);
		const int team = (int)e->pev->team;
		int kind;
		if (team == side && (e->IsPlayer() || (e->pev->flags & FL_MONSTER)))
		{
			if (nFriends < MOST && e->IsAlive())
				friends[nFriends++] = W((e->pev->absmin + e->pev->absmax) * 0.5f);
			continue;
		}
		if (e->IsPlayer())
		{
			if (!e->IsAlive() || !IsFoe(side, team))
				continue;
			kind = GUN_INFANTRY;
		}
		else if (e->pev->flags & FL_MONSTER)
		{
			if ((!IsFoe(side, team) && team != 99) || e->pev->deadflag != DEAD_NO)
				continue;
			kind = GUN_INFANTRY;
		}
		else if (VehicleOf(e)) // (a shell in flight is none)
		{
			if (!IsFoe(side, team) || e->pev->iuser3 || ((int)e->pev->vuser2.y & 32)) // a wreck; one in its own smoke
				continue;
			kind = GUN_VEHICLE;
		}
		else if (!strcmp(cls, "st_building") || !strcmp(cls, "turret"))
		{
			if (!IsFoe(side, team))
				continue;
			kind = GUN_BUILDING;
		}
		else
			continue;
		const Vector at = (e->pev->absmin + e->pev->absmax) * 0.5f;
		if (!GunnerReaches((at - eye).Length(), kind, cannon, menReach))
			continue;
		if (!SightReach(SightOf(AiSight(), kind == GUN_INFANTRY), (at - eye).Length()) || SmokeHides(eye, at))
			continue; // the haze, or a tank's smoke, hides it from a player as well
		TraceResult tr;
		UTIL_TraceLine(eye, at, dont_ignore_monsters, edict(), &tr);
		if (tr.flFraction < 1.0f && tr.pHit != e->edict())
			continue;
		if (nCould >= MOST)
			break;
		could[nCould] = e;
		scores[nCould++] = GunnerScore((at - eye).Length(), kind, cannon);
	}
	// the best one with nobody of its own in the way
	const float blast = cannon ? T().weapons[w[0]].radius : 0;
	for (int left = nCould; left > 0; left--)
	{
		int best = -1;
		for (int i = 0; i < nCould; i++)
			if (could[i] && (best < 0 || scores[i] < scores[best]))
				best = i;
		const V3 at = W((could[best]->pev->absmin + could[best]->pev->absmax) * 0.5f);
		bool clear = true;
		for (int i = 0; i < nFriends && clear; i++)
			clear = !FriendInLine(W(eye), at, friends[i]) && !(blast > 0 && FriendInBlast(at, friends[i], blast));
		if (clear)
		{
			m_hAiTarget = could[best];
			return;
		}
		could[best] = NULL;
	}
}

// Aim()'s part for the AI gunner: the turret turned toward the target (the cannon lifted for its shell's fall). Returns the turn.
float CH9Vehicle::PilotGunAim(float dt)
{
	if (!AiGunner())
	{
		m_hAiTarget = NULL;
		m_flAiLaid = 0;
		return 0;
	}
	if (gpGlobals->time >= m_flAiScanAt)
	{
		m_flAiScanAt = gpGlobals->time + GUN_LOOK;
		AiGunScan();
	}
	CBaseEntity* e = m_hAiTarget;
	if (!e)
	{
		m_flAiLaid = 0;
		return 0;
	}
	const Type& t = T();
	int w[2];
	TurretWeapons(t, w);
	const Weapon& gun = t.weapons[w[0]];
	const Vector pivot = World(TurnYaw(t.gunPivot, t.turretPivot, m_tu.yaw));
	const Vector at = (e->pev->absmin + e->pev->absmax) * 0.5f;
	float wantYaw, wantPitch;
	DirAngles(LocalDir(at - pivot), wantYaw, wantPitch);
	if (gun.kind == WPN_CANNON)
		wantPitch += GunnerLift((at - pivot).Length(), gun.speed, GRAVITY * gun.gravity);
	const float turned = TurretStepOf(t, m_tu, wantYaw, wantPitch, dt);
	m_flAiErr = Max(fabsf(AngleDiff(wantYaw, m_tu.yaw)), fabsf(wantPitch - m_tu.pitch));
	m_flAiLaid = m_flAiErr <= 5.0f ? m_flAiLaid + dt : 0;
	m_flAiDist = (at - pivot).Length();
	m_flAiBlur = SightBlur(AiSightOf(e), m_flAiDist);
	return turned;
}

// Whether the AI gunner may shell a mark: within the artillery's range, and nobody of his side, no vehicle and no building of theirs
// where a shell can land and hurt (st_arty_radius + st_arty_spread, and a man's few steps while it flies).
bool CH9Vehicle::ArtyMarkSafe(const Vector& at)
{
	const float range = (at - pev->origin).Length2D();
	if (range < StCvar("st_arty_min", 2000) || range > StCvar("st_arty_max", 10000))
		return false;
	const int side = (int)pev->team;
	const float reach = StCvar("st_arty_radius", T().weapons[0].radius) + StCvar("st_arty_spread", 150) + 50;
	CBaseEntity* e = NULL;
	while ((e = UTIL_FindEntityInSphere(e, at, reach)) != NULL)
	{
		if ((int)e->pev->team != side)
			continue;
		const char* cls = STRING(e->pev->classname);
		if (e->IsPlayer() || (e->pev->flags & FL_MONSTER) ? e->IsAlive() && !(e->pev->effects & EF_NODRAW)
				: (VehicleOf(e) && !e->pev->iuser3) || !strcmp(cls, "st_building"))
			return false;
	}
	return true;
}

// AimArty()'s part: the AI gunner's target. He keeps his mark while it may be shelled, else takes a designator's (kind 4) before the
// others, each kind in the side's order; none that may be shelled: he holds his fire. Looked over once a second, or as a mark goes.
bool CH9Vehicle::PilotArtyMark()
{
	if (!AiGunner() || m_nMarks <= 0)
		return false;
	int now = -1;
	for (int i = 0; i < m_nMarks; i++)
		if (m_iMarkSlot[i] == m_iTarget)
			now = i;
	if (gpGlobals->time >= m_flArtyLook || (now < 0 && m_iTarget >= 0))
	{
		m_flArtyLook = gpGlobals->time + 1;
		if (now >= 0 && !ArtyMarkSafe(m_vecMarks[now]))
			now = -1;
		for (int designated = 1; designated >= 0 && now < 0; designated--)
			for (int i = 0; i < m_nMarks && now < 0; i++)
				if ((m_iMarkKind[i] == 4) == (designated == 1) && ArtyMarkSafe(m_vecMarks[i]))
					now = i;
		m_iTarget = now >= 0 ? m_iMarkSlot[now] : -1;
	}
	if (now < 0)
		return false;
	m_vecTarget = m_vecMarks[now];
	return true;
}

// Weapons()'s part: the AI gunner fires the turret's guns when laid (the cannon at vehicles and buildings or anything past an MG's
// work, an MG at infantry); the artillery fires on its mark once laid. Its shots are its bot driver's, else the vehicle's own (a soldier at
// the gun is no player: a person at the wheel is not to blame for his shots).
void CH9Vehicle::PilotGunFire()
{
	if (!AiGunner())
		return;
	const Type& t = T();
	CBasePlayer* by = AiMan() ? NULL : Crew(DriverSeat(t));
	int w[2];
	const int nw = TurretWeapons(t, w);
	if (t.indirect)
	{
		// an AI-driven piece that stands with a mark deploys, and fires once laid
		if (AiAtWheel() && m_iDeploy == DEP_TRAVEL && m_nMarks > 0 && fabsf(m_mo.speed) < CRAWL && m_pilot.state != PILOT_DRIVE)
			Deploy(true);
		if (m_iDeploy == DEP_SET && m_bLaid && nw > 0)
			FireArty(w[0], by);
		return;
	}
	CBaseEntity* e = m_hAiTarget;
	if (!e || nw <= 0 || !SightReach(AiSightOf(e), m_flAiDist)) // (it drew back into the haze since the last look)
		return;
	const float blur = m_flAiBlur;
	const bool cannon = t.weapons[w[0]].kind == WPN_CANNON;
	const int seat = TurretSeat(t, Occupied()) >= 0 ? TurretSeat(t, Occupied()) : DriverSeat(t);
	const bool infantry = e->IsPlayer() || (e->pev->flags & FL_MONSTER);
	if (cannon && (!infantry || nw < 2))
	{
		if (GunnerFires(m_flAiErr, m_flAiLaid, true, m_flAiDist, blur))
		{
			m_flWild = blur;
			Fire(seat, w[0], by);
			m_flWild = 1;
		}
	}
	else
	{
		const int mg = cannon ? w[1] : w[0];
		if (mg >= 0 && t.weapons[mg].on == ON_GUN && GunnerFires(m_flAiErr, m_flAiLaid, false, m_flAiDist, blur))
		{
			m_flWild = blur;
			Fire(seat, mg, by);
			m_flWild = 1;
		}
	}
}

// ---- the commands ----------------------------------------------------------------------------------------------------------------------

// h9_veh_pilot <vehicle> go <x> <y> <z> [arrive] [share] | stop | off | status
static void CmdPilot()
{
	CH9Vehicle* v = ArgVehicle(1);
	const char* what = CMD_ARGC() > 2 ? CMD_ARGV(2) : "";
	if (!v || !what[0])
	{
		g_engfuncs.pfnServerPrint("h9_veh_pilot <vehicle> go <x> <y> <z> [arrive] [speed share] | stop | off | status\n");
		return;
	}
	if (FStrEq(what, "status"))
	{
		v->PilotStatus();
		return;
	}
	if (v->IsWreck())
		return;
	if (FStrEq(what, "stop"))
		v->PilotSet(v->AiAtWheel() ? PILOT_HOLD : PILOT_OFF);
	else if (FStrEq(what, "off"))
		v->PilotSet(PILOT_OFF);
	else if (FStrEq(what, "go") && CMD_ARGC() > 5)
	{
		if (!v->AiAtWheel())
		{
			g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_pilot: #%d has no AI at the wheel (a bot in the driver's seat, or h9_veh_aidriver)\n", v->entindex()));
			return;
		}
		const Vector goal(atof(CMD_ARGV(3)), atof(CMD_ARGV(4)), atof(CMD_ARGV(5)));
		const float arrive = CMD_ARGC() > 6 ? (float)atof(CMD_ARGV(6)) : PILOT_ARRIVE;
		const float share = CMD_ARGC() > 7 ? (float)atof(CMD_ARGV(7)) : 1.0f;
		v->PilotGoTo(goal, arrive, share);
	}
	else if ((FStrEq(what, "land") || FStrEq(what, "circle")) && CMD_ARGC() > 5 && v->IsAir())
	{
		if (!v->AiAtWheel())
		{
			g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_pilot: #%d has no AI in the pilot's seat (a bot, or h9_veh_aidriver)\n", v->entindex()));
			return;
		}
		const float more = CMD_ARGC() > 6 ? (float)atof(CMD_ARGV(6)) : 0;
		v->AirPilotGoTo(FStrEq(what, "land") ? h9heli::FLY_LAND : h9heli::FLY_CIRCLE, Vector(atof(CMD_ARGV(3)), atof(CMD_ARGV(4)), atof(CMD_ARGV(5))), 0, 1, more, CMD_ARGC() > 7 && atoi(CMD_ARGV(7)) != 0);
	}
	else
		g_engfuncs.pfnServerPrint("h9_veh_pilot <vehicle> go <x> <y> <z> [arrive] [speed share] | stop | off | status\n");
}

// h9_veh_aidriver <vehicle> <entity|0>
static void CmdAiDriver()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (!v || CMD_ARGC() < 3)
	{
		g_engfuncs.pfnServerPrint("h9_veh_aidriver <vehicle> <entity|0>\n");
		return;
	}
	const int index = atoi(CMD_ARGV(2));
	CBaseEntity* p = NULL;
	if (index > gpGlobals->maxClients && index < gpGlobals->maxEntities)
	{
		edict_t* e = INDEXENT(index);
		if (e && !e->free && e->pvPrivateData)
			p = CBaseEntity::Instance(e);
	}
	if (index != 0 && !p)
	{
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_aidriver: #%d is no entity that can drive\n", index));
		return;
	}
	if (!v->SetAiDriver(p))
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_aidriver: #%d's driver's seat is not free for #%d\n", v->entindex(), index));
}

// h9_veh_aigunner <vehicle> <entity|0> [seat]: an AI soldier (an entity that is no player, hidden and held by whoever sends it) at the turret's gun;
// in a helicopter or gunship at the gun of a seat of its own (1 on), seat 0: he leaves whichever he has (entity 0: all of them do)
static void CmdAiGunner()
{
	CH9Vehicle* v = ArgVehicle(1);
	if (!v || CMD_ARGC() < 3)
	{
		g_engfuncs.pfnServerPrint("h9_veh_aigunner <vehicle> <entity|0>\n");
		return;
	}
	const int index = atoi(CMD_ARGV(2));
	CBaseEntity* p = NULL;
	if (index > gpGlobals->maxClients && index < gpGlobals->maxEntities)
	{
		edict_t* e = INDEXENT(index);
		if (e && !e->free && e->pvPrivateData)
			p = CBaseEntity::Instance(e);
	}
	if (index != 0 && !p)
	{
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_aigunner: #%d is no entity that can man a gun\n", index));
		return;
	}
	if (v->IsAir())
	{
		const int seat = CMD_ARGC() > 3 ? atoi(CMD_ARGV(3)) : 0;
		if (!v->SetAirMan(p, seat - 1))
			g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_aigunner: #%d has no free gun at seat %d for #%d\n", v->entindex(), seat, index));
		return;
	}
	if (!v->SetAiMan(p))
		g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh_aigunner: #%d has no free gun for #%d\n", v->entindex(), index));
}

static void H9Vehicle_AiInit()
{
	CVAR_REGISTER(&s_cvSoldierGun);
	g_engfuncs.pfnAddServerCommand("h9_veh_aigunner", CmdAiGunner);
	CVAR_REGISTER(&s_cvPilotDebug);
	CVAR_REGISTER(&s_cvAiGun);
	g_engfuncs.pfnAddServerCommand("h9_veh_pilot", CmdPilot);
	g_engfuncs.pfnAddServerCommand("h9_veh_aidriver", CmdAiDriver);
}
