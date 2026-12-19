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
*    h9_veh_pilot <vehicle> stop | off | status                     stand braked / the driver's own keys / say where it is
*    h9_veh_aidriver <vehicle> <entity|0>                           an entity that is no player at the wheel (0: none); refused while
*                                                                  a player has the seat or h9_veh_driver keeps it for someone
*  h9_veh_pilot_debug 1 draws each AI vehicle's way for everyone (a line a stretch, once a second) and 2 also says where each is in the
*  server's console once a second.
***/

static cvar_t s_cvPilotDebug = {"h9_veh_pilot_debug", "0", 0};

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

// An AI at the wheel: a bot in the driver's seat, or the AI driver.
bool CH9Vehicle::AiAtWheel()
{
	CBasePlayer* p = Crew(DriverSeat(T()));
	if (p)
		return (p->pev->flags & FL_FAKECLIENT) != 0;
	return AiDriver() != NULL;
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

// A way to the goal from where it stands now (the pilot asks again when it stalls).
void CH9Vehicle::PilotPlan(const V3& goal, float arrive, float share, bool again)
{
	const DriveNet& net = NetOfMap();
	V3 way[MAX_WAY];
	const int n = PlanWay(net, W(pev->origin), goal, way, MAX_WAY, 600.0f);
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
	PilotPlan(W(goal), arrive, share, false);
	UpdateFields();
	pev->nextthink = gpGlobals->time;
}

void CH9Vehicle::PilotSet(int state)
{
	PilotStop(m_pilot, state);
	UpdateFields();
}

// The think's part while the pilot drives: its keys for this think, stepped as a driver's command is.
void CH9Vehicle::PilotDrive(float dt)
{
	DriverNow();
	m_nCmds = 0;
	m_flSilent = 0;
	if (m_pilot.wantPlan && m_pilot.state == PILOT_DRIVE && s_lastPlan != gpGlobals->time)
		PilotPlan(m_pilot.goal, m_pilot.arrive, m_pilot.share, true);
	CH9VehSense sense(edict());
	const int buttons = PilotStep(m_pilot, T(), m_flTop, GetBody(), &sense, dt);
	StepBody(InputOf(buttons, true, m_bDeployed), dt);
	if (m_bWreck)
		return;
	AfterStep(dt);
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
	static const char* const states[6] = {"off", "driving", "arrived", "held", "stuck", "no way"};
	const Pilot& p = m_pilot;
	CBaseEntity* ai = AiDriver();
	CBasePlayer* bot = Crew(DriverSeat(T()));
	g_engfuncs.pfnServerPrint(UTIL_VarArgs("h9_veh #%d %s at %.0f %.0f %.0f speed %.0f: pilot %s (%s), goal %.0f %.0f %.0f, way %d/%d, %.0f left, "
		"trouble %s, backs %d, new ways %d, side points %d\n", entindex(), T().title, pev->origin.x, pev->origin.y, pev->origin.z, m_mo.speed,
		states[p.state >= 0 && p.state < 6 ? p.state : 0], ai ? UTIL_VarArgs("AI driver #%d", ai->entindex()) : (bot ? "a bot" : "nobody AI"),
		p.goal.x, p.goal.y, p.goal.z, p.at, p.n, p.left, p.trouble < 1e8f ? UTIL_VarArgs("%.0f ahead", p.trouble) : "none", p.backs, p.replans,
		p.detours));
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

static void H9Vehicle_AiInit()
{
	CVAR_REGISTER(&s_cvPilotDebug);
	g_engfuncs.pfnAddServerCommand("h9_veh_pilot", CmdPilot);
	g_engfuncs.pfnAddServerCommand("h9_veh_aidriver", CmdAiDriver);
}
