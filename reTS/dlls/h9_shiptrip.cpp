/***
 *
 *	HAVOC 9: the local ship trip, a DEVELOPMENT tool. A player on their own PC flies a ship from a port to open space and back,
 *	with no central server and no peer-to-peer: a map change stands in for the change of server.
 *
 *	Off unless "h9_ship_devtrip 1" is set (default 0, never saved), and never on a dedicated server whatever the cvar says. Only
 *	the host (player 1) and the server console can use it. Setting it to 0 ends a trip under way and leaves the map as it is.
 *	To take it out of the build: remove this file from dlls\CMakeLists.txt and the H9ShipTrip_ lines in game.cpp and client.cpp.
 *	Nothing else uses it; landing and take-off (h9_subbsp.cpp) do not need it.
 *
 *	- Use key at the ship's cockpit terminal (its info_target ship_terminal), twice: undock when docked, dock when in space.
 *	- h9_ship_undock              from the bay to open space (h9_tsrp_space), with everyone who is aboard
 *	- h9_ship_dock [map] [bay]    from open space to a port; without a map, the port it came from, else h9_ship_devport
 *	- h9_ship_board [bay]         the host steps aboard a docked ship; h9_ship_leave puts them back outside
 *
 *	The trip: engines and shake for a few seconds, each rider's place aboard is noted, the map changes, the ship stands on the new
 *	map (the space map has its own; at a port it is placed in the bay), and each rider is put back on the same spot once they
 *	have spawned. A spot that is blocked becomes the ship's boarding point. Nothing is written to disk or to any database.
 *	ASCII only.
 *
 ****/

#include "extdll.h"
#include "util.h"
#include "cbase.h"
#include "player.h"
#include "h9_subbsp.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace
{
const char* const SPACE_MAP = "h9_tsrp_space";
constexpr int MAX_RIDERS = 128;
constexpr float LEAVE_SECONDS = 6.0f;	// engines and shake before the map changes
constexpr float SETTLE_SECONDS = 0.5f;	// a rider has been alive this long before being put aboard: other spawn code is done
constexpr float ARRIVE_LIMIT = 180.0f;	// after this the trip ends, whoever is still loading
constexpr float CONFIRM_SECONDS = 6.0f; // the second press of the use key
constexpr float TERMINAL_REACH = 110.0f;
constexpr float FEET = 36.0f;			// a standing player's origin over the feet

cvar_t h9_ship_devtrip = {"h9_ship_devtrip", "0", 0};
cvar_t h9_ship_devport = {"h9_ship_devport", "h9_tsrp_spaceport", 0};

enum Phase
{
	IDLE,
	LEAVING,
	ARRIVING
};

struct Rider
{
	bool aboard = false;
	char name[32] = "";
	Vector feet, angles; // the feet, from the ship's origin
	float aliveSince = 0;
};

struct Trip
{
	Phase phase = IDLE;
	std::string bsp, from, to;
	int toBay = 0;
	float until = 0, nextShake = 0;
	bool changed = false, placed = false; // the map change is ordered; the ship is ordered into its bay
	Rider riders[MAX_RIDERS + 1];
};

Trip g_trip;
std::string g_lastPort; // where the ship undocked last, for the way back
int g_lastBay = 1;
float g_confirmUntil = 0;
bool g_useHeld = false;

void Say(const char* format, ...)
{
	char line[192];
	va_list args;
	va_start(args, format);
	vsnprintf(line, sizeof(line), format, args);
	va_end(args);
	g_engfuncs.pfnServerPrint("h9 trip: ");
	g_engfuncs.pfnServerPrint(line);
	g_engfuncs.pfnServerPrint("\n");
	for (char* c = line; *c; c++)
		if (*c == '%') // the client reads the text as a format
			*c = ' ';
	if (CBaseEntity* host = UTIL_PlayerByIndex(1))
		ClientPrint(host->pev, HUD_PRINTCENTER, line);
}

bool Alive(CBaseEntity* p)
{
	return p && p->IsPlayer() && p->IsAlive() && p->pev->iuser1 == 0 && p->pev->movetype != MOVETYPE_NONE;
}

CBaseEntity* Host()
{
	CBaseEntity* p = UTIL_PlayerByIndex(1);
	return Alive(p) ? p : nullptr;
}

bool InSpace()
{
	return !stricmp(STRING(gpGlobals->mapname), SPACE_MAP);
}

// For the commands: says why when the tool cannot be used.
bool Ready()
{
	if (IS_DEDICATED_SERVER())
		g_engfuncs.pfnServerPrint("h9 trip: a local development tool, not for a dedicated server\n");
	else if (h9_ship_devtrip.value == 0)
		g_engfuncs.pfnServerPrint("h9 trip: off. h9_ship_devtrip 1 turns this local development tool on\n");
	else if (!Host())
		g_engfuncs.pfnServerPrint("h9 trip: spawn first\n");
	else if (g_trip.phase != IDLE)
		Say("The ship is already on its way");
	else
		return true;
	return false;
}

void End()
{
	H9Ship ship;
	if (g_trip.phase == LEAVING && !stricmp(STRING(gpGlobals->mapname), g_trip.from.c_str()) && H9Ship_Find(g_trip.bsp.c_str(), -1, ship))
		H9Ship_Thrust(ship, false);
	g_trip = Trip();
}

void Put(CBaseEntity* p, const Vector& origin, const Vector& angles)
{
	p->pev->velocity = g_vecZero;
	p->pev->basevelocity = g_vecZero;
	UTIL_SetOrigin(p->pev, origin);
	p->pev->angles = p->pev->v_angle = Vector(angles.x, angles.y, 0);
	p->pev->fixangle = 1;
}

bool Fits(CBaseEntity* p, const Vector& origin)
{
	TraceResult tr;
	UTIL_TraceHull(origin, origin, dont_ignore_monsters, human_hull, p->edict(), &tr);
	return 0 == tr.fStartSolid && 0 == tr.fAllSolid;
}

// Aboard at a spot of the ship's, or at its boarding point when something stands there. False when neither is free.
bool PutAboard(CBaseEntity* p, const H9Ship& ship, const Vector* feet, const Vector& angles)
{
	if (feet)
	{
		const Vector at = ship.entity->pev->origin + *feet + Vector(0, 0, FEET + 1);
		if (Fits(p, at))
		{
			Put(p, at, angles);
			return true;
		}
	}
	CBaseEntity* door = H9Ship_Part(ship, "ship_boarding");
	if (!door || !Fits(p, door->pev->origin))
		return false;
	Put(p, door->pev->origin, angles);
	return true;
}

void Leave(const H9Ship& ship, const char* to, int toBay)
{
	g_trip = Trip();
	g_trip.phase = LEAVING;
	g_trip.bsp = ship.bsp;
	g_trip.from = STRING(gpGlobals->mapname);
	g_trip.to = to;
	g_trip.toBay = toBay;
	g_trip.until = gpGlobals->time + LEAVE_SECONDS;
	H9Ship_Clamps(ship);
	H9Ship_Thrust(ship, true);
}

void Undock()
{
	H9Ship ship;
	if (InSpace())
		return Say("The ship is already in open space");
	if (!H9Ship_Around(Host()->pev->origin, ship) || !ship.parked)
		return Say("Go aboard a docked ship first");
	if (!IS_MAP_VALID(const_cast<char*>(SPACE_MAP)))
		return Say("The map %s is missing", SPACE_MAP);
	g_lastPort = STRING(gpGlobals->mapname);
	g_lastBay = V_max(1, ship.bay);
	Leave(ship, SPACE_MAP, 0);
	Say("Undocking");
}

void Dock(const std::string& map, int bay)
{
	H9Ship ship;
	if (!InSpace())
		return Say("The ship docks from open space");
	if (!H9Ship_Around(Host()->pev->origin, ship))
		return Say("Go aboard the ship first");
	for (char c : map)
		if (!isalnum(static_cast<unsigned char>(c)) && c != '_' && c != '-')
			return Say("That is not a map name");
	std::string why;
	if (!H9Ship_PortTakes(map.c_str(), bay, ship.bsp, why))
		return Say("Cannot dock at %s: %s", map.c_str(), why.c_str());
	Leave(ship, map.c_str(), bay);
	Say("Docking at %s, bay %d", map.c_str(), bay);
}

void DockDefault()
{
	if (g_lastPort.empty())
		Dock(h9_ship_devport.string, 1);
	else
		Dock(std::string(g_lastPort), g_lastBay);
}

void CmdUndock()
{
	if (Ready())
		Undock();
}

void CmdDock()
{
	if (!Ready())
		return;
	if (CMD_ARGC() < 2)
		return DockDefault();
	const std::string map = CMD_ARGV(1);
	Dock(map, CMD_ARGC() > 2 ? atoi(CMD_ARGV(2)) : 1);
}

void CmdBoard()
{
	if (!Ready())
		return;
	H9Ship ship;
	const int bay = CMD_ARGC() > 1 ? atoi(CMD_ARGV(1)) : 1;
	if (!H9Ship_Find(nullptr, InSpace() ? -1 : bay, ship))
		return Say("No ship stands in bay %d", bay);
	if (!ship.parked)
		return Say("The ship is still moving");
	if (!PutAboard(Host(), ship, nullptr, g_vecZero))
		return Say("Something blocks the way aboard");
	Say("Aboard. The cockpit terminal flies the ship");
}

void CmdLeave()
{
	if (!Ready())
		return;
	if (InSpace())
		return Say("There is only space outside");
	for (const char* cls : {"info_player_deathmatch", "info_player_start"})
	{
		CBaseEntity* spot = nullptr;
		while ((spot = UTIL_FindEntityByClassname(spot, cls)) != nullptr)
			if (Fits(Host(), spot->pev->origin + Vector(0, 0, 1)))
				return Put(Host(), spot->pev->origin + Vector(0, 0, 1), spot->pev->angles);
	}
	Say("No free spot outside");
}

// The use key at the cockpit terminal: the first press says what the second will do.
void Terminal()
{
	CBaseEntity* host = Host();
	const bool use = host && (host->pev->button & IN_USE) != 0;
	const bool pressed = use && !g_useHeld;
	g_useHeld = use;
	if (g_confirmUntil > gpGlobals->time + CONFIRM_SECONDS)
		g_confirmUntil = 0; // set by another map's clock
	if (!pressed)
		return;
	H9Ship ship;
	if (!H9Ship_Around(host->pev->origin, ship) || !ship.parked)
		return;
	CBaseEntity* terminal = H9Ship_Part(ship, "ship_terminal");
	if (!terminal || (terminal->pev->origin - host->pev->origin).Length() > TERMINAL_REACH)
		return;
	if (gpGlobals->time < g_confirmUntil)
	{
		g_confirmUntil = 0;
		if (InSpace())
			DockDefault();
		else
			Undock();
		return;
	}
	g_confirmUntil = gpGlobals->time + CONFIRM_SECONDS;
	if (InSpace())
		Say("Ship terminal: in open space. Use again to dock at %s", g_lastPort.empty() ? h9_ship_devport.string : g_lastPort.c_str());
	else
		Say("Ship terminal: docked. Use again to undock");
}

void LeavingFrame()
{
	if (g_trip.changed)
	{
		// ordered, and the old map still runs: the engine refused it
		if (gpGlobals->time > g_trip.until + 5)
		{
			Say("The map did not change; the ship stays");
			End();
		}
		return;
	}
	H9Ship ship;
	if (!Host() || !H9Ship_Around(Host()->pev->origin, ship) || g_trip.bsp != ship.bsp)
	{
		Say("The pilot left the ship; it stays");
		return End();
	}
	if (gpGlobals->time >= g_trip.nextShake)
	{
		g_trip.nextShake = gpGlobals->time + 0.4f;
		const float gone = 1.0f - V_max(0.0f, g_trip.until - gpGlobals->time) / LEAVE_SECONDS;
		UTIL_ScreenShake(ship.entity->pev->origin + (ship.mins + ship.maxs) * 0.5f, 2.0f + 6.0f * gone, 120.0f, 0.7f, (ship.maxs - ship.mins).Length());
	}
	if (gpGlobals->time < g_trip.until)
		return;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_RIDERS; i++)
	{
		CBaseEntity* p = UTIL_PlayerByIndex(i);
		H9Ship theirs;
		if (!Alive(p) || !H9Ship_Around(p->pev->origin, theirs) || theirs.entity != ship.entity)
			continue;
		Rider& r = g_trip.riders[i];
		r.aboard = true;
		snprintf(r.name, sizeof(r.name), "%s", STRING(p->pev->netname));
		r.feet = p->pev->origin + Vector(0, 0, p->pev->mins.z) - ship.entity->pev->origin;
		r.angles = p->pev->v_angle;
	}
	H9Ship_Thrust(ship, false);
	g_trip.changed = true;
	SERVER_COMMAND(const_cast<char*>(("changelevel " + g_trip.to + "\n").c_str()));
}

void ArrivingFrame()
{
	if (gpGlobals->time > g_trip.until)
	{
		Say("The trip ended: not everyone came aboard in time");
		return End();
	}
	if (g_trip.toBay > 0 && !g_trip.placed)
	{
		g_trip.placed = true;
		char cmd[160];
		snprintf(cmd, sizeof(cmd), "h9_ship_land %d 0 %s\n", g_trip.toBay, g_trip.bsp.c_str());
		SERVER_COMMAND(cmd);
		return;
	}
	H9Ship ship;
	if (!H9Ship_Find(g_trip.bsp.c_str(), g_trip.toBay > 0 ? g_trip.toBay : -1, ship))
		return; // the order runs on a later frame
	bool waiting = false;
	for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_RIDERS; i++)
	{
		Rider& r = g_trip.riders[i];
		if (!r.aboard)
			continue;
		CBaseEntity* p = UTIL_PlayerByIndex(i);
		if (!Alive(p) || strncmp(r.name, STRING(p->pev->netname), sizeof(r.name) - 1) != 0)
		{
			r.aliveSince = 0;
			waiting = true;
			continue;
		}
		if (r.aliveSince <= 0)
			r.aliveSince = gpGlobals->time;
		if (gpGlobals->time < r.aliveSince + SETTLE_SECONDS || !PutAboard(p, ship, &r.feet, r.angles))
		{
			waiting = true;
			continue;
		}
		r.aboard = false;
		if (i != 1)
			continue;
		H9Ship_Clamps(ship);
		UTIL_ScreenShake(p->pev->origin, 6.0f, 120.0f, 1.5f, 400.0f);
		if (g_trip.toBay > 0)
			Say("Docked at %s, bay %d", g_trip.to.c_str(), g_trip.toBay);
		else
			Say("In open space. The cockpit terminal docks the ship");
	}
	if (!waiting)
		End();
}
} // namespace

// Called from GameDLLInit.
void H9ShipTrip_Init()
{
	CVAR_REGISTER(&h9_ship_devtrip);
	CVAR_REGISTER(&h9_ship_devport);
	g_engfuncs.pfnAddServerCommand("h9_ship_undock", CmdUndock);
	g_engfuncs.pfnAddServerCommand("h9_ship_dock", CmdDock);
	g_engfuncs.pfnAddServerCommand("h9_ship_board", CmdBoard);
	g_engfuncs.pfnAddServerCommand("h9_ship_leave", CmdLeave);
}

// Called from StartFrame.
void H9ShipTrip_Frame()
{
	if (h9_ship_devtrip.value == 0 || IS_DEDICATED_SERVER())
	{
		if (g_trip.phase != IDLE)
			End();
		return;
	}
	const char* map = STRING(gpGlobals->mapname);
	if (g_trip.phase == LEAVING && g_trip.changed && !stricmp(map, g_trip.to.c_str()))
	{
		g_trip.phase = ARRIVING;
		g_trip.until = gpGlobals->time + ARRIVE_LIMIT;
	}
	else if ((g_trip.phase == LEAVING && stricmp(map, g_trip.from.c_str())) || (g_trip.phase == ARRIVING && stricmp(map, g_trip.to.c_str())))
		End(); // someone changed the map to another one

	if (g_trip.phase == LEAVING)
		LeavingFrame();
	else if (g_trip.phase == ARRIVING)
		ArrivingFrame();
	else
		Terminal();
}
