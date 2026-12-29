// This is an open source non-commercial project. Dear PVS-Studio, please check it.
// PVS-Studio Static Code Analyzer for C, C++, C#, and Java: http://www.viva64.com
/*
 *    This file is part of RCBot.
 *
 *    RCBot by Paul Murphy adapted from botman's template 3.
 *
 *    RCBot is free software; you can redistribute it and/or modify it
 *    under the terms of the GNU General Public License as published by the
 *    Free Software Foundation; either version 2 of the License, or (at
 *    your option) any later version.
 *
 *    RCBot is distributed in the hope that it will be useful, but
 *    WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *    General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with RCBot; if not, write to the Free Software Foundation,
 *    Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 *    In addition, as a special exception, the author gives permission to
 *    link the code of this program with the Half-Life Game Engine ("HL
 *    Engine") and Modified Game Libraries ("MODs") developed by Valve,
 *    L.L.C ("Valve").  You must obey the GNU General Public License in all
 *    respects for all of the code used other than the HL Engine and MODs
 *    from Valve.  If you modify this file, you may extend this exception
 *    to your version of the file, but you are not obligated to do so.  If
 *    you do not wish to do so, delete this exception statement from your
 *    version.
 *
 */

 //////////////////////////////////////////////////
 // RCBOT : Paul Murphy @ {cheeseh@rcbot.net}
 //
 // (http://www.rcbot.net)
 //
 // Based on botman's High Ping Bastard bot
 //
 // (http://planethalflife.com/botman/)
 //
 // bot.cpp
 //
 //////////////////////////////////////////////////
 //
 // Bot functions
 //

#include "extdll.h"

#ifndef RCBOT_META_BUILD
#include "util.h"
#else
#include "h_export_meta.h"
#include "meta_api.h"
#ifndef _WIN32
#include <dlfcn.h> // CHANGE 61
#endif
#endif
#include "cbase.h" // Need CBASE for classify()
//#include "player.h"
#include "bot_const.h"
#include "bot.h"
#include "bot_ns.h"
#include "waypoint.h"
#include "bot_weapons.h"
#include "perceptron.h"
#include "bot_visibles.h"
#include "bot_haze.h"
#include "bot_sight.h"
#include "bot_air.h"
#include "bot_ground.h"
#include "bot_round.h"
#include "entity_state.h"
//#include "megahal.h"
#include "actionutility.h"
#include "bot_objective.h"
#include "bot_briefcase.h"
#include "studio.h"

#include "usercmd.h"

#include <sys/types.h>
#include <sys/stat.h>

// for logging
#include <algorithm>
#include <ctime>

// BOT GLOBALS

// engine functions
extern DLL_FUNCTIONS gFunctionTable;

// quick waypoint access
extern CWaypointLocations WaypointLocations;

extern CBotGlobals gBotGlobals; // defined in DLL.CPP

// all waypoints
extern WAYPOINTS waypoints;

// how many there are
extern int num_waypoints;

// Roaming citizens (CHANGE 8): the settings tsrp_roambots.sma gives them, read once a second.
// ROAMING CITIZENS, over CBot::IsRoamer, says what each one does.
namespace
{
	constexpr float ROAM_WALK_SPEED = 120.0f;
	constexpr float ROAM_GOAL_NEAREST = 512.0f;
	constexpr float ROAM_GOAL_FARTHEST = 3072.0f;
	constexpr float ROAM_PAUSE_LEAST = 3.0f;
	constexpr float ROAM_PAUSE_MOST = 10.0f;
	constexpr int ROAM_GOAL_TRIES = 64;
	constexpr float ROAM_PROGRESS_DISTANCE = 64.0f;  // this far from where it last got to is progress
	constexpr float ROAM_REGOAL_AFTER = 5.0f;        // seconds without progress before it gives its goal up
	constexpr float ROAM_UNSTICK_AFTER = 12.0f;      // before it asks the plugin to move it elsewhere
	constexpr float ROAM_UNSTICK_AGAIN = 2.0f;       // and again this often while it still gets nowhere
	constexpr float ROAM_FAILED_GOAL_MEMORY = 30.0f; // a goal given up is not picked again for this long
	constexpr float ROAM_MOVED_AWAY = 256.0f;        // farther than this in one frame is a teleport
	constexpr float ROAM_FISTS_AGAIN = 2.0f;         // how often a citizen fighting back asks for its fists
	constexpr float ROAM_DEFEND_TIME = 30.0f;        // how long it fights its attacker without being hurt again
	constexpr int ROAM_TEAM_SHARED = 4;              // the team all player-made factions are on (CHANGE 22)
	constexpr int ROAM_TOWNS = 8;                    // the most towns tsrp_roambots_town_boxes lists (CHANGE 15)
	constexpr int ROAM_SIEGE = 1 << ROAM_TOWNS;      // among a roamer's town bits: it is in a siege, and "opens later" waypoints are goals too (CHANGE 22)
	constexpr float ROAM_WALKUP_NEAR = 72.0f;        // this near the player it was sent to, a roamer stands and faces him (CHANGE 20)
	constexpr float ROAM_WALKUP_STRAIGHT = 600.0f;   // nearer than this, with nothing between, it walks straight at him
	constexpr float ROAM_WALKUP_HURRY = 1.7f;        // how many times its walk it goes on such an errand
	constexpr float ROAM_WALKUP_MOVED = 200.0f;      // he has moved this far from where its way leads: a new way
	constexpr float ROAM_FOLLOW_NEAR = 140.0f;       // this near the player it follows, a roamer stands and looks about (CHANGE 21)
	constexpr float ROAM_FOLLOW_AGAIN = 200.0f;      // and goes on when he is farther than this
	constexpr float ROAM_FOLLOW_RUN = 260.0f;        // it runs when he is farther than this

	struct RoamSettings
	{
		bool bOn = false;
		bool bArmed = false;
		bool bDefend = false;
		bool bHostile = false;
		int iHostileTeam = 0;
		float fDefendTime = ROAM_DEFEND_TIME;
		float fWalk = ROAM_WALK_SPEED;
		int iPause = 0;
		float fNextRead = 0.0f;

		// Faction roamers (CHANGE 15), by edict index: the teams each is hostile to, bit (team - 1), -1 for a citizen; the towns
		// it keeps to, bit (town), 0 for anywhere. The towns' boxes, in the order of their bits.
		int iFactionHostile[MAX_PLAYERS + 1] = {};
		int iFactionTowns[MAX_PLAYERS + 1] = {};
		int iTowns = 0;
		Vector vTownMin[ROAM_TOWNS];
		Vector vTownMax[ROAM_TOWNS];

		// One bot and one player (CHANGE 20), by the bot's edict index: the player it is set on and the player it is sent to, 0 for none.
		int iTarget[MAX_PLAYERS + 1] = {};
		int iWalkUp[MAX_PLAYERS + 1] = {};
		int iFollow[MAX_PLAYERS + 1] = {}; // the player it follows (CHANGE 21)
		int iSide[MAX_PLAYERS + 1] = {};   // by edict index, the side of who is on the team the player-made factions share (CHANGE 22)

		// The wanted (CHANGE 20), by the player's edict index: the teams whose bots attack him on sight, bit (team - 1); and whom no bot attacks.
		int iWanted[MAX_PLAYERS + 1] = {};
		int iSpared[MAX_PLAYERS + 1] = {};
		int iWantedTeams = 0;
	};

	RoamSettings g_Roam;

	// ONE BOT, ONE PLAYER, AND THE WANTED (CHANGES 20 and 21). Five cvars the plugins set, read here once a second, all edict indices, a space
	// between the entries. One that does not exist reads "" and changes nothing.
	//   tsrp_roambots_targets   "<bot>:<player>": the roamer fights this player, whatever team either is on, until the entry is gone
	//   tsrp_roambots_walkup    "<bot>:<player>": the roamer walks up to this player, in no fight, and stands facing him
	//   tsrp_roambots_follow    "<bot>:<player>": the roamer goes with this player, and fights as it does on its own
	//   arp_h9_wanted_for       "<player>:<teams>": the bots of these teams, bit (team - 1), attack him on sight
	//   arp_h9_wanted_spare     "<player>": no bot attacks him, whatever else is said (he is cuffed or in jail)
	// The first three are tsrp_roambots.sma's, the other two Apollo RP's ARP_H9Wanted.sma's, and these hold for every bot in TS.
	void RoamReadPairs(const char* szCvar, int (&iTable)[MAX_PLAYERS + 1], const bool bOn)
	{
		for (int& i : iTable)
			i = 0;

		const char* p = bOn ? CVAR_GET_STRING(szCvar) : nullptr;

		while (p != nullptr && *p != 0)
		{
			char* pEnd = nullptr;
			const long iKey = std::strtol(p, &pEnd, 10);
			if (pEnd == p)
				break;
			p = pEnd;

			long iValue = 1;

			if (*p == ':')
			{
				iValue = std::strtol(p + 1, &pEnd, 10);
				if (pEnd == p + 1)
					break;
				p = pEnd;
			}

			if (iKey >= 1 && iKey <= MAX_PLAYERS && iValue > 0)
				iTable[iKey] = static_cast<int>(iValue);

			while (*p == ' ')
				p++;
		}
	}

	// FACTION ROAMERS (CHANGE 15). tsrp_roambots.sma runs, beside its citizens, bots of the Middle Sea Republic and of the
	// Insurrection, and says what each may fight and where it keeps to in two cvars it sets, read here once a second:
	//   tsrp_roambots_factions     "<edict index>:<hostile>:<towns>" for each faction roamer, a space between: hostile is the
	//                              sides it is hostile to, bit (side - 1) (1 the Middle Sea Republic, 2 the Insurrection, 4 the
	//                              Proletarians; a side is the team, or RoamSide, CHANGE 22); towns the towns of tsrp_roambots_town_boxes it keeps to, bit (town), 0 anywhere;
	//                              with ROAM_SIEGE added the bot is in a siege of them (CHANGE 22)
	//   tsrp_roambots_town_boxes   "x1 y1 z1 x2 y2 z2" for each town, ";" between, two corners of its box
	// A bot that is not listed is a citizen, and CHANGE 8 and 14's rules are its own. Without the plugin both cvars read "".
	void RoamReadFactions(RoamSettings& roam)
	{
		for (int i = 0; i <= MAX_PLAYERS; i++)
		{
			roam.iFactionHostile[i] = -1;
			roam.iFactionTowns[i] = 0;
		}

		roam.iTowns = 0;

		if (!roam.bOn)
			return;

		const char* szBoxes = CVAR_GET_STRING("tsrp_roambots_town_boxes");

		while (szBoxes != nullptr && *szBoxes != 0 && roam.iTowns < ROAM_TOWNS)
		{
			float f[6];
			const char* p = szBoxes;
			int n = 0;

			for (; n < 6; n++)
			{
				char* pEnd = nullptr;
				f[n] = static_cast<float>(std::strtod(p, &pEnd));
				if (pEnd == p)
					break;
				p = pEnd;
			}

			if (n < 6)
				break;

			roam.vTownMin[roam.iTowns] = Vector(std::min(f[0], f[3]), std::min(f[1], f[4]), std::min(f[2], f[5]));
			roam.vTownMax[roam.iTowns] = Vector(std::max(f[0], f[3]), std::max(f[1], f[4]), std::max(f[2], f[5]));
			roam.iTowns++;

			szBoxes = std::strchr(p, ';');
			if (szBoxes != nullptr)
				szBoxes++;
		}

		const char* szFactions = CVAR_GET_STRING("tsrp_roambots_factions");
		const char* p = szFactions != nullptr ? szFactions : "";

		while (*p != 0)
		{
			char* pEnd = nullptr;
			const long iSlot = std::strtol(p, &pEnd, 10);
			if (pEnd == p || *pEnd != ':')
				break;
			p = pEnd + 1;

			const long iHostile = std::strtol(p, &pEnd, 10);
			if (pEnd == p || *pEnd != ':')
				break;
			p = pEnd + 1;

			const long iTownBits = std::strtol(p, &pEnd, 10);
			if (pEnd == p)
				break;
			p = pEnd;

			if (iSlot >= 1 && iSlot <= MAX_PLAYERS && iHostile >= 0)
			{
				roam.iFactionHostile[iSlot] = static_cast<int>(iHostile);
				roam.iFactionTowns[iSlot] = static_cast<int>(iTownBits);
			}

			while (*p == ' ')
				p++;
		}
	}

	// Whether a point lies in one of the towns of the bits (tsrp_roambots_town_boxes).
	bool RoamInTowns(const RoamSettings& roam, const Vector& v, const int iTownBits)
	{
		for (int t = 0; t < roam.iTowns; t++)
		{
			if (!(iTownBits & (1 << t)))
				continue;

			if (v.x >= roam.vTownMin[t].x && v.x <= roam.vTownMax[t].x && v.y >= roam.vTownMin[t].y && v.y <= roam.vTownMax[t].y &&
				v.z >= roam.vTownMin[t].z && v.z <= roam.vTownMax[t].z)
				return true;
		}

		return false;
	}

	const RoamSettings& RoamNow()
	{
		// the clock starts again at each map, so a read due far ahead of it is due now
		if (g_Roam.fNextRead <= gpGlobals->time || g_Roam.fNextRead > gpGlobals->time + 2.0f)
		{
			g_Roam.fNextRead = gpGlobals->time + 1.0f;
			g_Roam.bOn = gBotGlobals.IsMod(MOD_TS) && CVAR_GET_FLOAT("tsrp_roambots_active") > 0.0f;
			g_Roam.bArmed = CVAR_GET_FLOAT("tsrp_roambots_weapons") > 0.0f;
			g_Roam.bDefend = CVAR_GET_FLOAT("tsrp_roambots_defend") > 0.0f;
			g_Roam.bHostile = CVAR_GET_FLOAT("tsrp_roambots_insurgency") > 0.0f;
			g_Roam.iHostileTeam = static_cast<int>(CVAR_GET_FLOAT("tsrp_roambots_insurgent_team"));

			const float fDefendTime = CVAR_GET_FLOAT("tsrp_roambots_defend_time");
			g_Roam.fDefendTime = fDefendTime > 0.0f ? fDefendTime : ROAM_DEFEND_TIME;

			const float fWalk = CVAR_GET_FLOAT("tsrp_roambots_speed");
			g_Roam.fWalk = fWalk > 0.0f ? fWalk : ROAM_WALK_SPEED;

			const int iPause = static_cast<int>(CVAR_GET_FLOAT("tsrp_roambots_pause"));
			g_Roam.iPause = std::min(std::max(iPause, 0), 100);

			RoamReadFactions(g_Roam);

			RoamReadPairs("tsrp_roambots_targets", g_Roam.iTarget, g_Roam.bOn);
			RoamReadPairs("tsrp_roambots_walkup", g_Roam.iWalkUp, g_Roam.bOn);
			RoamReadPairs("tsrp_roambots_follow", g_Roam.iFollow, g_Roam.bOn);
			RoamReadPairs("tsrp_roambots_sides", g_Roam.iSide, g_Roam.bOn);
			RoamReadPairs("arp_h9_wanted_for", g_Roam.iWanted, gBotGlobals.IsMod(MOD_TS));
			RoamReadPairs("arp_h9_wanted_spare", g_Roam.iSpared, gBotGlobals.IsMod(MOD_TS));

			g_Roam.iWantedTeams = 0;
			for (const int iTeams : g_Roam.iWanted)
				g_Roam.iWantedTeams |= iTeams;
		}

		return g_Roam;
	}

	// The side a client is on (CHANGE 22): his team; on the team all player-made factions share, his faction's own number, which
	// tsrp_roambots.sma gives in tsrp_roambots_sides, "<edict index>:<side>" with a space between, 5 to 30, or 31 for a side that is
	// nobody's enemy. Who is not listed yet has the team's number, which no roamer is hostile to.
	int RoamSide(edict_t* pClient)
	{
		const int iSlot = ENTINDEX(pClient);

		if (pClient->v.team == ROAM_TEAM_SHARED && iSlot >= 1 && iSlot <= MAX_PLAYERS && RoamNow().iSide[iSlot] > 0)
			return RoamNow().iSide[iSlot];

		return pClient->v.team;
	}

	// Whether no bot may attack this client (arp_h9_wanted_spare, CHANGE 20).
	bool LawSpares(edict_t* pClient)
	{
		const int iSlot = ENTINDEX(pClient);

		return iSlot >= 1 && iSlot <= MAX_PLAYERS && RoamNow().iSpared[iSlot] != 0;
	}

	// Whether the bots of a team attack this client on sight (arp_h9_wanted_for, CHANGE 20).
	bool LawWants(edict_t* pClient, const int iTeam)
	{
		const int iSlot = ENTINDEX(pClient);

		return iSlot >= 1 && iSlot <= MAX_PLAYERS && iTeam >= 1 && iTeam <= 30 && (RoamNow().iWanted[iSlot] & (1 << (iTeam - 1))) != 0;
	}

	// Powerups (CHANGE 10): whether a bot may walk to a TS powerup and use one. Not while the
	// server's nopowerup is on, and not while ts_matchmode's match mode is on (tsm_enabled) with
	// its tsm_bot_powerups at 0. A cvar that does not exist holds no bot back, so without the
	// plugin this is the nopowerup test alone. Read once a second.
	struct PowerupSettings
	{
		bool bAllowed = true;
		float fNextRead = 0.0f;
	};

	PowerupSettings g_Powerups;

	bool BotPowerupsAllowed()
	{
		// the clock starts again at each map, so a read due far ahead of it is due now
		if (g_Powerups.fNextRead <= gpGlobals->time || g_Powerups.fNextRead > gpGlobals->time + 2.0f)
		{
			g_Powerups.fNextRead = gpGlobals->time + 1.0f;

			const cvar_t* pMode = CVAR_GET_POINTER("tsm_enabled");
			const cvar_t* pBots = CVAR_GET_POINTER("tsm_bot_powerups");
			const bool bHeldBack = pMode != nullptr && pMode->value > 0.0f && pBots != nullptr && pBots->value <= 0.0f;

			g_Powerups.bAllowed = CVAR_GET_FLOAT("nopowerup") <= 0.0f && !bHeldBack;
		}

		return g_Powerups.bAllowed;
	}

	// Mech weapons (CHANGE 13): the settings of a Mech bot's play with its M60 and its rocket launcher, read once a second. MECH
	// WEAPONS, over CBot::MechPlay, says what a bot does with them. The tsm_ ones belong to ts_matchmode and the server, the h9_ ones to
	// the game library (they say what a rocket and a pull of the trigger do). A cvar that does not exist reads as its default, so
	// without the plugin the bots play as the defaults say.
	//   tsm_bot_mech_rocket   0: a Mech bot plays its two weapons as any other bot does (default 1)
	//   tsm_bot_mech_dwell    seconds a Mech bot keeps the weapon it chose before it chooses the other (default 3)
	//   tsm_bot_mech_near     the nearest target it pulls the launcher at, in units (default 400)
	//   h9_mechrocket         0: the game library has no launcher (default 1)
	//   h9_mechrocket_speed, _radius, _rate, _reload, _clip, _salvo, _stagger, _selfdamage
	//   tsm_enabled, tsm_friendlyfire, mp_friendlyfire   whether a blast may hurt a teammate
	constexpr float MECH_LEAD_CAP = 1.5f;       // the longest lead on a moving target, in seconds of its walk
	constexpr float MECH_FOOT_RISE = 6.0f;      // the aim point above the floor under a standing target
	constexpr float MECH_FLOOR_SLACK = 48.0f;   // a line that ends this near the aim point has met the floor under it, not a wall
	constexpr float MECH_WALL_NEAR = 96.0f;     // a rocket that would burst nearer than this to the bot is not fired
	constexpr float MECH_WATCH_FROM = 0.03f;    // the rocket of a pull is looked for from this long after the pull
	constexpr float MECH_WATCH_UNTIL = 0.6f;    // and the pull is counted as launching nothing after this
	constexpr float MECH_GROUP_EVERY = 0.5f;    // the enemies near the target are counted this often
	constexpr float MECH_LOOK_EVERY = 0.1f;     // the situation is worked out this often
	constexpr float MECH_AIM_OFFSET = 0.35f;    // the share of the usual aim error that a rocket gets (its blast covers the rest)
	constexpr int MECH_ROCKET_SCAN = 256;       // rockets looked at when the one of a pull is looked for (a salvo is four of them)
	constexpr int MECH_LOG_FIRST = 40;          // lines logged without the debug level, a map

	struct MechSettings
	{
		bool bOn = true;
		bool bLauncher = true;
		mech::Tuning tune;
		float fSpeed = 900.0f;
		float fRadius = 200.0f;
		float fRate = 1.5f;
		float fReload = 2.5f;
		int iClip = 1;
		int iSalvo = 1;
		float fStagger = 0.12f;
		bool bSelfDamage = false;
		bool bFriendlyFire = false;
		float fNextRead = 0.0f;
	};

	MechSettings g_Mech;

	float MechCvar(const char* szName, const float fDefault)
	{
		const cvar_t* pCvar = CVAR_GET_POINTER(szName);

		return pCvar != nullptr ? pCvar->value : fDefault;
	}

	// THE HAZE (CHANGE 35): h9_ai_sight, from h9_weather.sma once a second: how far a player can make out a man right now through haze,
	// weather and view distance; 0: no limit, or a server without it. haze:: (bot_haze.h) is the arithmetic
	float HazeSight()
	{
		static float fSight = 0.0f;
		static float fNextRead = 0.0f;

		// the clock starts again at each map
		if (fNextRead <= gpGlobals->time || fNextRead > gpGlobals->time + 1.0f)
		{
			fNextRead = gpGlobals->time + 0.5f;
			fSight = MechCvar("h9_ai_sight", 0.0f);
		}

		return fSight;
	}

	const MechSettings& MechNow()
	{
		// the clock starts again at each map, so a read due far ahead of it is due now
		if (g_Mech.fNextRead <= gpGlobals->time || g_Mech.fNextRead > gpGlobals->time + 2.0f)
		{
			const mech::Tuning stock;

			g_Mech.fNextRead = gpGlobals->time + 1.0f;

			g_Mech.bOn = MechCvar("tsm_bot_mech_rocket", 1.0f) > 0.0f;
			g_Mech.bLauncher = MechCvar("h9_mechrocket", 1.0f) != 0.0f;

			const float fDwell = MechCvar("tsm_bot_mech_dwell", 0.0f);
			const float fNear = MechCvar("tsm_bot_mech_near", 0.0f);

			g_Mech.tune.dwell = fDwell > 0.0f ? std::min(std::max(fDwell, 0.5f), 30.0f) : stock.dwell;
			g_Mech.tune.minFire = fNear > 0.0f ? std::min(std::max(fNear, 128.0f), 1500.0f) : stock.minFire;

			g_Mech.fSpeed = std::min(std::max(MechCvar("h9_mechrocket_speed", 900.0f), 100.0f), 4000.0f);
			g_Mech.fRadius = std::min(std::max(MechCvar("h9_mechrocket_radius", 200.0f), 32.0f), 1000.0f);
			g_Mech.fRate = std::min(std::max(MechCvar("h9_mechrocket_rate", 1.5f), 0.1f), 30.0f);
			g_Mech.fReload = std::min(std::max(MechCvar("h9_mechrocket_reload", 2.5f), 0.5f), 30.0f);
			g_Mech.iClip = static_cast<int>(std::min(std::max(MechCvar("h9_mechrocket_clip", 1.0f), 1.0f), 30.0f));
			g_Mech.iSalvo = static_cast<int>(std::min(std::max(MechCvar("h9_mechrocket_salvo", 1.0f), 1.0f), 8.0f));
			g_Mech.fStagger = std::min(std::max(MechCvar("h9_mechrocket_stagger", 0.12f), 0.03f), 1.0f);
			g_Mech.bSelfDamage = MechCvar("h9_mechrocket_selfdamage", 0.0f) != 0.0f;

			// a dry launcher that stays in hand is loaded again a salvo, an idle wait and a reload after the pull: the bot waits for it
			// that long, and counts it as loaded a little after
			g_Mech.tune.reloadAssume = mech::salvoTime(g_Mech.iSalvo, g_Mech.fStagger) + mech::reloadSeconds(g_Mech.fReload) + 1.5f;
			g_Mech.tune.reloadWait = g_Mech.tune.reloadAssume + 1.0f;

			// the plugin undoes a teammate's damage while its match mode is on and tsm_friendlyfire is 0; the game's own switch
			// stands where no match mode runs
			g_Mech.bFriendlyFire = MechCvar("tsm_enabled", 0.0f) > 0.0f ? MechCvar("tsm_friendlyfire", 0.0f) > 0.0f :
				MechCvar("mp_friendlyfire", 0.0f) > 0.0f;
		}

		return g_Mech;
	}

	// Objective play (CHANGE 11): whether the bots play the objectives of the map's mode, what they know of them, and the
	// post objplan::plan (bot_objective.h) gives each of them, all worked out together once a second. BOT OBJECTIVES, over
	// CBot::ObjPlay, says what a bot does with its post.
	static_assert(MAX_PLAYERS <= objplan::MAX_BOTS, "the planner has a place for every player slot");

	constexpr int OBJ_MAX_ROWS = 96;                  // objectives read from the map at once (48 before Strategy's buildings, CHANGE 29)
	constexpr int OBJ_RING_WPTS = 12;                 // waypoints inside a ring that a bot may stand on
	constexpr int OBJ_MAX_BLOCKED = 4;                // objectives one bot has given up at a time
	constexpr int OBJ_FREE_PCT = 25;                  // percent of a side's bots left to fight and roam as before
	constexpr int OBJ_PER_OBJ = 4;                    // most bots on one point or zone
	constexpr int OBJ_MAX_NEW = 4;                    // bots of a side that take a new post in one plan
	constexpr int OBJ_MAX_NEW_AT_START = 99;          // and in the first plan of a round, when every bot needs one
	constexpr int OBJ_STARTS_PER_READ = 16;           // bots that start a post in one second: the paths of a wave are spread
	constexpr float OBJ_REFRESH_EVERY = 1.0f;         // the settings, the objectives and the plan are worked out this often
	constexpr float OBJ_WPT_HEIGHT = 36.0f;           // a waypoint, and a standing player's origin, lies this far above the floor
	constexpr float OBJ_WPT_Z_RANGE = 72.0f;          // a ring's waypoints lie within this of its floor and that height
	constexpr float OBJ_RING_WPT_SHARE = 0.6f;        // a ring's waypoints lie within this share of its radius, as far as a bot counts as at it
	constexpr float OBJ_GUARD_RADIUS = 192.0f;        // how near its flag a guard stands
	constexpr float OBJ_TOWARD_RANGE = 6000.0f;      // and the nearest one to an order's mark, at most this far (CHANGE 63)
	constexpr float OBJ_NEAR_WPT_RANGE = 400.0f;      // the nearest waypoint to a mark with none inside, at most this far
	constexpr float OBJ_HERE_SHARE = 0.6f;            // a bot is at a ring when this share of its radius from the middle
	constexpr float OBJ_STRAIGHT_FLAT = 160.0f;       // within this across the floor a bot walks straight to its mark
	constexpr float OBJ_STRAIGHT_HEIGHT = 64.0f;      // and within this of its height
	constexpr float OBJ_AT_GOAL = 96.0f;              // a bot is at its goal waypoint within this
	constexpr float OBJ_ESCORT_STAY = 250.0f;         // an escort stands this near its carrier
	constexpr float OBJ_ESCORT_FOLLOW = 400.0f;       // and follows when he is farther
	constexpr float OBJ_HUNT_CLOSE = 64.0f;           // a hunter stops this near the carrier it hunts
	constexpr float OBJ_RETRACK_MOVE = 300.0f;        // a carrier that moved this far since a path was asked for needs a new one
	constexpr float OBJ_ASK_AGAIN = 2.0f;             // seconds before a bot asks for another path
	constexpr float OBJ_ASK_FAR = 2.0f;               // and before one sent far, whose asks are spent, asks anew (CHANGE 63)
	constexpr int OBJ_ASKS_PER_MARK = 3;              // paths a bot asks for toward one mark before it just walks
	constexpr float OBJ_PROGRESS_DISTANCE = 64.0f;    // walking straight, this far from where it last got to is progress
	constexpr float OBJ_OFF_FAR = 3000.0f;            // OFF THE WAYPOINTS (CHANGE 36): the nearest waypoint is looked for this far
	constexpr float OBJ_OFF_STRAIGHT = 900.0f;        // a mark no farther than this is walked to first
	constexpr float OBJ_PROGRESS_TIME = 5.0f;         // seconds without progress before it gives its post up
	constexpr float OBJ_BLOCK_FOR = 25.0f;            // a post given up is not taken again for this long
	constexpr float OBJ_HURT_GRACE = 1.5f;            // a carrier hurt this lately fights back
	constexpr float OBJ_SHUFFLE_LEAST = 8.0f;         // a bot holding a ring walks to another of its waypoints this often
	constexpr float OBJ_SHUFFLE_MOST = 14.0f;

	struct ObjWorld
	{
		bool bOn = false;                  // the switch is on, a mode runs and its round is live
		bool bStock = false;               // the mode is TS's own capture game, read from the game's own entities (CHANGE 12)
		objplan::Mode mode = objplan::MODE_NONE;
		float fNextRead = 0.0f;
		float fPadRadius = 72.0f;          // tsm_cf_pad_radius
		unsigned int uRound = 0;           // counts the rounds that went live, to change which bots are left free
		bool bWasOn = false;
		int iStarts = 0;                   // bots that started a post since the last read
		int nRows = 0;
		objplan::Obj row[OBJ_MAX_ROWS];
		int iEdict[OBJ_MAX_ROWS];          // the edict index a row was read from
		int nWpt[OBJ_MAX_ROWS];            // waypoints inside a row's ring or around its flag
		int iWpt[OBJ_MAX_ROWS][OBJ_RING_WPTS];
		int iNearWpt[OBJ_MAX_ROWS];        // the waypoint nearest the row's mark, -1 for none
		objplan::Assign assign[MAX_PLAYERS + 1];   // by edict index
	};

	ObjWorld g_Obj;

	// STRATEGY (CHANGE 29). docs\BOT_OBJECTIVES.txt 2.5 and 2.6: st_zones publishes each zone as Assault's ring (tsm_cap) with the sides
	// that may move it now (iuser4) and its neutral defenders alive inside it (fuser4); st_build makes every building, frame, barricade
	// and command truck an st_building (an MG Tower a turret) with its side in team, its kind in iuser1 and its state in iuser2 (0 a
	// frame, 1 finished, 2 being razed, 3 a wreck). While the map is played as Strategy (tsm_enabled on, tsm_pres_mode "strategy"):
	//   - the zones are played as Assault's points, with Strategy's rules, and the buildings give posts (objplan::strategyDemands):
	//     ATTACK the other side's truck and barracks, DEFEND a building of the side whose health falls, BUILD a frame of the side
	//     (the bot walks up to it, looks at it and holds the use key, which st_build counts as a builder: no tool is needed)
	//   - the other side's st_building is an enemy, as its turret is (CHANGE 7), and is shot when no player, monster or soldier is
	//     in sight; a barricade only when it stands in the bot's way. The neutral defenders (soldiers of side 99) and the other
	//     side's soldiers are enemies on sight
	// Every other mode sees none of it.
	constexpr float ST_HURT_FOR = 12.0f;              // a building whose health fell this lately is being hurt
	constexpr int ST_HURT_RECORDS = 192;              // buildings whose health is watched
	constexpr float ST_BLD_WPT_NEAREST = 24.0f;       // a building's waypoints lie this far from its box at least
	constexpr float ST_BLD_WPT_FARTHEST = 400.0f;     // and this far at most
	constexpr int ST_BUILD_GOALS = 3;                 // a builder walks to one of the nearest few
	constexpr float ST_BUILD_REACH = 44.0f;           // a builder works this near the frame's box, across the floor (st_eng_range is 96 from the eye)
	constexpr float ST_ATTACK_STANDOFF = 350.0f;      // an attacker stands this far outside the building's half width
	constexpr float ST_DEFEND_NEAR = 300.0f;          // a defender stays this near it
	constexpr int ST_NEUTRAL_SIDE = 99;               // the side of a neutral defender (ts_strategy.sma ST_NEUTRAL)
	constexpr float ST_BLOCK_CHECK_EVERY = 0.3f;      // how often a bot looks for a barricade in its way

	struct StratSettings
	{
		bool bOn = false;
		bool bSight = false; // rcbot_st_sight (CHANGE 52)
		float fNextRead = 0.0f;
	};

	StratSettings g_Strat;
	float g_fStratBlockNext[MAX_PLAYERS + 1] = {};   // by edict index: when a bot next looks for a barricade in its way

	// Whether the map is played as Strategy, read once a second. The clock starts again at each map.
	bool StratOn()
	{
		if (g_Strat.fNextRead <= gpGlobals->time || g_Strat.fNextRead > gpGlobals->time + 2.0f)
		{
			g_Strat.fNextRead = gpGlobals->time + 1.0f;

			const char* szMode = CVAR_GET_STRING("tsm_pres_mode");

			g_Strat.bOn = gBotGlobals.IsMod(MOD_TS) && CVAR_GET_FLOAT("tsm_enabled") > 0.0f && szMode != nullptr &&
				std::strcmp(szMode, "strategy") == 0;
			g_Strat.bSight = g_Strat.bOn && CVAR_GET_FLOAT("rcbot_st_sight") > 0.0f;

			// how many sides fight (CHANGE 48): 2, but where the plugins say 3 or 4 for this map (st_sides_play; no such cvar: 2)
			objplan::setSides(g_Strat.bOn ? static_cast<int>(CVAR_GET_FLOAT("st_sides_play")) : 2);

			// three or four sides: those with nobody on them are out, nothing of theirs is attacked (CHANGE 53)
			if (objplan::g_sides > 2)
			{
				int iHere = 0;

				for (int i = 1; i <= gpGlobals->maxClients; i++)
				{
					const edict_t* pPlayer = INDEXENT(i);

					if (pPlayer != nullptr && !pPlayer->free && (pPlayer->v.flags & FL_CLIENT) && pPlayer->v.netname != 0)
						iHere |= objplan::sideBit(pPlayer->v.team);
				}

				objplan::setOut(objplan::sideBits() & ~iHere);
			}
			else
				objplan::setOut(0);
		}

		return g_Strat.bOn;
	}

	// A building's health as last read, to tell one that is being hurt: st_build keeps no "under attack" mark on the entity, and a
	// finished building's health falls only by a hit (repair raises it).
	struct BldHealth
	{
		int iIndex = 0;
		int iSerial = 0;
		float fHealth = 0.0f;
		float fHurtUntil = 0.0f;
		float fSeen = 0.0f;
	};

	BldHealth g_BldHealth[ST_HURT_RECORDS];

	bool StratBuildingHurt(const edict_t* pEnt, const float fNow)
	{
		const int iIndex = ENTINDEX(const_cast<edict_t*>(pEnt));
		BldHealth* pRec = nullptr;
		BldHealth* pOldest = nullptr;

		for (BldHealth& r : g_BldHealth)
		{
			if (r.iIndex == iIndex && r.iSerial == pEnt->serialnumber && r.fSeen <= fNow)
			{
				pRec = &r;
				break;
			}

			// a record of another map (its clock ahead of this one's) is the first to go
			if (pOldest == nullptr || r.fSeen > fNow || (pOldest->fSeen <= fNow && r.fSeen < pOldest->fSeen))
				pOldest = &r;
		}

		if (pRec == nullptr)
		{
			*pOldest = BldHealth();
			pOldest->iIndex = iIndex;
			pOldest->iSerial = pEnt->serialnumber;
			pOldest->fHealth = pEnt->v.health;
			pOldest->fSeen = fNow;
			return false;
		}

		if (pEnt->v.health < pRec->fHealth - 0.5f)
			pRec->fHurtUntil = fNow + ST_HURT_FOR;

		pRec->fHealth = pEnt->v.health;
		pRec->fSeen = fNow;

		return pRec->fHurtUntil > fNow;
	}

	// VEHICLES (CHANGE 31): reTS's h9_veh_tank, h9_veh_apc, h9_veh_truck (not its shell, h9_veh_shell).
	// THE VEHICLES' SMOKE (CHANGE 35): a ground vehicle's cloud hides what is in it and behind it for the 6 s that bit 32 of its vuser2.y is
	// set. Looked for four times a second.
	bool SmokeBetween(const Vector& vFrom, const Vector& vTo)
	{
		static Vector vClouds[16];
		static int iClouds = 0;
		static float fNextLook = 0.0f;

		if (fNextLook <= gpGlobals->time || fNextLook > gpGlobals->time + 1.0f)
		{
			static const char* const szClasses[] = { "h9_veh_tank", "h9_veh_apc", "h9_veh_truck", "h9_veh_buggy", "h9_veh_arty" };

			fNextLook = gpGlobals->time + 0.25f;
			iClouds = 0;

			for (const char* szClass : szClasses)
			{
				edict_t* pEnt = nullptr;

				while (iClouds < 16 && (pEnt = UTIL_FindEntityByClassname(pEnt, szClass)) != nullptr)
				{
					if ((static_cast<int>(pEnt->v.vuser2.y) & 32) != 0 && pEnt->v.iuser3 != 1)
						vClouds[iClouds++] = pEnt->v.origin + Vector(0.0f, 0.0f, 50.0f);
				}
			}
		}

		for (int i = 0; i < iClouds; i++)
		{
			if (haze::throughCloud(&vFrom.x, &vTo.x, &vClouds[i].x))
				return true;
		}

		return false;
	}

	bool StratIsVehicle(const edict_t* pEnt)
	{
		if (pEnt == nullptr || pEnt->free)
			return false;

		const char* szClassname = STRING(pEnt->v.classname);

		return std::strncmp(szClassname, "h9_veh_", 7) == 0 && std::strcmp(szClassname, "h9_veh_shell") != 0;
	}

	// CHANGE 58: the building or the standing vehicle a bot walks round, by edict index.
	struct RoundState
	{
		edict_t* pThing = nullptr;
		float fNext = 0.0f;    // when it looks ahead again
		float fUntil = 0.0f;   // it keeps to the way round until then
		unsigned iShut = 0;    // corners it stood at and did not get past (bot_round.h)
		float fShut = 0.0f;    // until when they count
		int iCorner = -1;
	};
	RoundState g_StratRound[MAX_PLAYERS + 1];

	constexpr float ST_ROUND_EVERY = 0.2f;    // between two looks ahead
	constexpr float ST_ROUND_AHEAD = 160.0f;  // how far it looks

	around::Box StratBoxOf(const edict_t* pEnt)
	{
		return { pEnt->v.absmin.x, pEnt->v.absmin.y, pEnt->v.absmax.x, pEnt->v.absmax.y };
	}

	// What a bot goes round: a building (a frame, a tower's turret too) or a vehicle that stands, of whatever side, and higher than it can jump.
	bool StratRoundThing(const edict_t* pBot, const edict_t* pEnt)
	{
		if (pEnt == nullptr || pEnt->free || pEnt == pBot->v.owner || pEnt->v.solid == SOLID_NOT || pEnt->v.solid == SOLID_TRIGGER)
			return false;

		const bool bVehicle = StratIsVehicle(pEnt);

		if (!bVehicle && std::strcmp(STRING(pEnt->v.classname), "st_building") != 0 && std::strcmp(STRING(pEnt->v.classname), "turret") != 0)
			return false;
		if (bVehicle && std::fabs(pEnt->v.fuser2) > 40.0f)   // its speed; its velocity is always 0 (CHANGE 64)
			return false;

		return pEnt->v.absmax.z - pBot->v.absmin.z > around::HOP && pEnt->v.absmin.z < pBot->v.absmax.z;
	}

	// Where the bot walks to now, on its way to vGoal: true with a corner of what stands in the way in vOut.
	bool StratRound(edict_t* pBot, const Vector& vGoal, const edict_t* pShootDown, Vector& vOut)
	{
		const int iSelf = ENTINDEX(pBot);

		if (iSelf < 1 || iSelf > MAX_PLAYERS)
			return false;

		RoundState& r = g_StratRound[iSelf];
		const float fNow = gpGlobals->time;

		if (r.fNext <= fNow || r.fNext > fNow + 1.0f)
		{
			r.fNext = fNow + ST_ROUND_EVERY;

			Vector vAhead = vGoal - pBot->v.origin;
			vAhead.z = 0.0f;
			const float fFar = vAhead.Length();

			if (fFar > 1.0f)
			{
				TraceResult tr;

				vAhead = pBot->v.origin + vAhead * (std::min(fFar, ST_ROUND_AHEAD) / fFar);
				TRACE_HULL(pBot->v.origin, vAhead, dont_ignore_monsters, head_hull, pBot, &tr);

				if (tr.pHit != nullptr && (tr.flFraction < 1.0f || tr.fStartSolid) && tr.pHit != pShootDown && StratRoundThing(pBot, tr.pHit))
				{
					if (r.pThing != tr.pHit)
						r.iShut = 0;
					r.pThing = tr.pHit;
					r.fUntil = fNow + 1.5f;
				}
			}
			if (r.fShut <= fNow || r.fShut > fNow + 60.0f)
				r.iShut = 0;
		}

		if (r.pThing == nullptr || r.fUntil <= fNow || r.fUntil > fNow + 3.0f || !StratRoundThing(pBot, r.pThing))
		{
			r.pThing = nullptr;
			return false;
		}

		around::P out = { 0.0f, 0.0f };

		if (!around::next(StratBoxOf(r.pThing), { pBot->v.origin.x, pBot->v.origin.y }, { vGoal.x, vGoal.y }, r.iShut, out, r.iCorner))
		{
			r.iCorner = -1;
			return false;
		}
		vOut = Vector(out.x, out.y, pBot->v.origin.z);
		return true;
	}

	// The bot does not get on: true when that is at a building or a vehicle, which no jump helps against. The corner it makes for is shut then,
	// for a while, and it tries the other way round.
	bool StratStuckAt(edict_t* pBot)
	{
		const int iSelf = ENTINDEX(pBot);

		if (iSelf < 1 || iSelf > MAX_PLAYERS)
			return false;

		RoundState& r = g_StratRound[iSelf];

		if (r.pThing == nullptr || r.fUntil <= gpGlobals->time || r.fUntil > gpGlobals->time + 3.0f || !StratRoundThing(pBot, r.pThing) ||
			around::gap(StratBoxOf(r.pThing), { pBot->v.origin.x, pBot->v.origin.y }) > around::WIDE + 24.0f)
			return false;
		if (r.iCorner >= 0)
		{
			r.iShut |= 1u << r.iCorner;
			r.fShut = gpGlobals->time + 8.0f;
		}
		return true;
	}

	// A building's kind and state as st_build publishes them; the command truck from M3 is a vehicle: BK_TRUCK, finished or a wreck.
	void StratKindState(const edict_t* pEnt, int& iKind, int& iState)
	{
		if (StratIsVehicle(pEnt))
		{
			iKind = pEnt->v.iuser1 == objplan::VT_TRUCK ? objplan::BK_TRUCK : 0;
			iState = pEnt->v.iuser3 ? objplan::BS_WRECK : objplan::BS_DONE;
			return;
		}

		iKind = pEnt->v.iuser1;
		iState = pEnt->v.iuser2;
	}

	// Whether a vehicle of Strategy is an enemy of a side: the other side's, standing (a neutral one is nobody's).
	bool StratVehicleIsEnemy(const edict_t* pEnt, const int iSide)
	{
		return objplan::vehIsEnemy(iSide, static_cast<int>(pEnt->v.team), pEnt->v.iuser3 != 0, pEnt->v.takedamage != DAMAGE_NO);
	}

	// CHANGE 61: mp.dll's H9_ExposedAt, looked up once: which of the people in a vehicle's open seats, or at a tower's gun, can be hit from vEye,
	// and where (his seat + 1, a tower's man 1, 0 nobody). It knows each seat's shield, rim and door. nullptr: an older mp.dll.
	typedef int (*EXPOSEDAT_FN)(const edict_t* pEnt, const float* pEye, const edict_t* pSelf, float* pAt);

	EXPOSEDAT_FN GameExposedAt()
	{
		static bool bLooked = false;
		static EXPOSEDAT_FN pFn = nullptr;

		if (bLooked || gpGamedllFuncs == nullptr || gpGamedllFuncs->dllapi_table == nullptr)
			return pFn;

		bLooked = true;
		void* pInGame = reinterpret_cast<void*>(gpGamedllFuncs->dllapi_table->pfnSpawn);
#ifdef _WIN32
		MEMORY_BASIC_INFORMATION mem;

		if (pInGame != nullptr && VirtualQuery(pInGame, &mem, sizeof mem))
			pFn = reinterpret_cast<EXPOSEDAT_FN>(GetProcAddress(static_cast<HMODULE>(mem.AllocationBase), "H9_ExposedAt"));
#else
		Dl_info info;

		if (pInGame != nullptr && dladdr(pInGame, &info))
			if (void* pLib = dlopen(info.dli_fname, RTLD_NOW))
				pFn = reinterpret_cast<EXPOSEDAT_FN>(dlsym(pLib, "H9_ExposedAt"));
#endif
		return pFn;
	}

	// CHANGE 60, 61: somebody of this vehicle or tower who is not behind steel, where to aim at him from vEye. Bullets do next to nothing to a tank
	// or a tower; to him they do all they do to a man. Drivers and passengers of a buggy, hatch and door gunners, the man at a tower's gun.
	bool StratGunnerAt(edict_t* pEnt, const Vector& vEye, edict_t* pSelf, Vector& vAt)
	{
		if (pEnt == nullptr || pEnt->free)
			return false;

		const bool bVehicle = StratIsVehicle(pEnt);

		if (!bVehicle && std::strcmp(STRING(pEnt->v.classname), "turret") != 0)
			return false;

		if (const EXPOSEDAT_FN pFn = GameExposedAt())
		{
			float flAt[3] = {0.0f, 0.0f, 0.0f};
			const float flEye[3] = {vEye.x, vEye.y, vEye.z};

			if (pFn(pEnt, flEye, pSelf, flAt) <= 0)
				return false;

			vAt = Vector(flAt[0], flAt[1], flAt[2]);
			return true;
		}

		// an older mp.dll: the first of them, in pev->movedir (0 0 0: nobody)
		if (!bVehicle || pEnt->v.iuser3 != 0 || pEnt->v.movedir == Vector(0, 0, 0))
			return false;

		vAt = pEnt->v.movedir;

		// not one from before the vehicle stood here
		if (vAt.x < pEnt->v.absmin.x - 64.0f || vAt.x > pEnt->v.absmax.x + 64.0f || vAt.y < pEnt->v.absmin.y - 64.0f || vAt.y > pEnt->v.absmax.y + 64.0f)
			return false;

		TraceResult tr;

		UTIL_TraceLine(vEye, vAt, dont_ignore_monsters, dont_ignore_glass, pSelf, &tr);

		return tr.flFraction >= 0.98f || tr.pHit == pEnt || (tr.vecEndPos - vAt).Length() < 24.0f;
	}

	// Whether a building of Strategy is an enemy of a side: the other side's, a frame, finished or being razed, not a wreck; a
	// barricade (bullets do a tenth to it) only when it stands in the bot's way, and then nobody's as well.
	bool StratBuildingIsEnemy(const edict_t* pEnt, const int iSide, const bool bInTheWay)
	{
		const int iOwner = pEnt->v.team;
		int iKind = 0;
		int iState = 0;

		StratKindState(pEnt, iKind, iState);

		if (!objplan::isSide(iSide))
			return false;

		if (iState < objplan::BS_FRAME || iState >= objplan::BS_WRECK || iKind < objplan::BK_TRUCK || iKind > objplan::BK_LAST)
			return false;

		if (objplan::isBarricade(iKind))
			return (bInTheWay || (pEnt->v.iuser4 & objplan::sideBit(iSide)) != 0) && iOwner != iSide;   // or it keeps the side out of a zone

		return objplan::isFoe(iSide, iOwner);
	}

	// What a bot is doing with its post, by edict index.
	struct ObjBot
	{
		bool bRunning = false;             // it has a BOT_TASK_TS_OBJECTIVE queued
		int iObj = 0;                      // its post: objective id, role and, for a carrier, the zone it goes for
		int iRole = 0;
		int iTarget = 0;
		int iGoalWpt = -1;                 // the waypoint it walks to, -1 for none
		int nAsks = 0;                     // paths asked for toward this mark
		float fNextAsk = 0.0f;
		float fNextShuffle = 0.0f;
		Vector vPathFor = Vector(0, 0, 0); // where a carrier it tracks was when a path was asked for
		bool bPathTracks = false;          // the path asked for last was to somebody it tracks
		float fNextCut = 0.0f;             // CHANGE 65: when it looks again whether its path is still the right one
		float fAskLeft = 0.0f;             // how far it was from the place that path was asked for
		objplan::Away Away;                // whether its paths lead it away from its place
		Vector vLook = Vector(0, 0, 0);    // where it was at the last look
		Vector vNowhere = Vector(0, 0, 0); // its place when a straight walk got nowhere
		float fFollowed = -999.0f;         // when it last followed a player, for the log
		int nCutStock = 0, nCutAway = 0;   // for rcbot_st_follow_log
		bool bHere = false;                // at its mark
		bool bWalking = false;             // walking straight to it
		Vector vProgressFrom = Vector(0, 0, 0);
		float fProgressTime = 0.0f;
		float fHealth = 0.0f;              // its health last think
		float fHurtTime = 0.0f;            // when it last lost some
		float fNextAdopt = 0.0f;
		float fNextCheck = 0.0f;
		int iNextBlock = 0;
		int iBlockedObj[OBJ_MAX_BLOCKED] = { 0, 0, 0, 0 };
		float fBlockedUntil[OBJ_MAX_BLOCKED] = { 0.0f, 0.0f, 0.0f, 0.0f };
		bool bCmd = false;                 // the post is the commander's order (CHANGE 30), not the plan's
		int iCmdSerial = 0;                // and that order's serial
		float fNextOff = 0.0f;             // OFF THE WAYPOINTS (CHANGE 36): when it looks again whether one is in reach
		bool bOff = false;                 // none is: no path can start here, it walks straight
		bool bOffAlt = false;              // to the other of the two places it can walk to: the mark, or the nearest waypoint
		int iOffWpt = -1;                  // that waypoint
		bool bNowhere = false;             // its straight walk got nowhere: a path, though its waypoint lies behind it (CHANGE 63)
		float fNextLook = 0.0f;            // when it looks for a drop ahead again
		Vector vOffTo = Vector(0, 0, 0);   // where it walks to until then
	};

	ObjBot g_ObjBot[MAX_PLAYERS + 1];

	// OFF THE WAYPOINTS (CHANGE 36), counted for the log since the map began: walks begun, those that came to a waypoint in reach, those
	// that came to the mark, times a bot got nowhere and tried the other place, turns made for a drop or water, stops with no safe way.
	struct OffCount
	{
		int nBegun = 0;
		int nToWpt = 0;
		int nToMark = 0;
		int nNowhere = 0;
		int nTurned = 0;
		int nNoWay = 0;
		int nWalled = 0;        // looks that left out a nearer waypoint behind a wall (CHANGE 41)
		float fNextLog = 0.0f;
		int nLogged = 0;
	};

	OffCount g_Off;

	// Written once a minute while it changes. The clock starts again at each map: so do the numbers.
	void OffLog(const float fNow)
	{
		if (g_Off.fNextLog > fNow + 61.0f)
			g_Off = OffCount();

		if (fNow < g_Off.fNextLog)
			return;

		g_Off.fNextLog = fNow + 60.0f;

		const int nAll = g_Off.nBegun + g_Off.nToWpt + g_Off.nToMark + g_Off.nNowhere + g_Off.nTurned + g_Off.nNoWay;

		if (nAll == g_Off.nLogged)
			return;

		g_Off.nLogged = nAll;
		UTIL_LogPrintf("[RCBOT OFF] walks off the waypoints: %d begun, %d came to a waypoint, %d to the mark; %d times nowhere, %d turned from a drop, %d stopped at one; %d looks left out a nearer one behind a wall\n",
			g_Off.nBegun, g_Off.nToWpt, g_Off.nToMark, g_Off.nNowhere, g_Off.nTurned, g_Off.nNoWay, g_Off.nWalled);
	}

	// Whether something steep stands in the first steps of the straight way to a place (CHANGE 41): a wall, even for a bot that ducks. A slope it
	// can walk up is none. Rustwater's north base: outside its low wall the nearest waypoint is the one inside, and bots pushed into the wall for good.
	bool OffWalled(edict_t* pBot, const Vector& vFrom, const Vector& vTo)
	{
		constexpr float LOOK = 200.0f;
		constexpr float STEEP = 0.7f;

		const Vector vUp = Vector(0.0f, 0.0f, 20.0f);
		const Vector vWay = vTo - vFrom;
		const float fLength = vWay.Length();

		if (fLength < 1.0f)
			return false;

		TraceResult tr;

		TRACE_HULL(vFrom + vUp, vFrom + vUp + vWay * (std::min(fLength, LOOK) / fLength), ignore_monsters, head_hull, pBot, &tr);

		return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction < 1.0f && tr.vecPlaneNormal.z < STEEP;
	}

	// Whether the next steps from a place in a flat direction are on ground: no fall that hurts, no water, slime or lava. What stands in
	// the way ends the look: that is no drop.
	bool OffStepsSafe(edict_t* pBot, const Vector& vFrom, const Vector& vDir)
	{
		constexpr float STEPS[3] = { 40.0f, 88.0f, 144.0f };
		constexpr float FALL_MOST = 170.0f;            // from the bot's middle down to the next ground's middle

		TraceResult tr;
		float fZ = vFrom.z;

		for (const float fStep : STEPS)
		{
			const Vector vAt = Vector(vFrom.x + vDir.x * fStep, vFrom.y + vDir.y * fStep, fZ + 20.0f);

			TRACE_HULL(Vector(vFrom.x, vFrom.y, fZ + 20.0f), vAt, ignore_monsters, human_hull, pBot, &tr);

			if (tr.fStartSolid || tr.fAllSolid || tr.flFraction < 1.0f)
				return true;

			TRACE_HULL(vAt, vAt - Vector(0.0f, 0.0f, FALL_MOST + 20.0f), ignore_monsters, human_hull, pBot, &tr);

			if (tr.fStartSolid || tr.fAllSolid)
				return true;

			if (tr.flFraction >= 1.0f)
				return false;

			const int iContents = POINT_CONTENTS(tr.vecEndPos);

			if (iContents == CONTENTS_WATER || iContents == CONTENTS_SLIME || iContents == CONTENTS_LAVA)
				return false;

			fZ = tr.vecEndPos.z;
		}

		return true;
	}

	// COMMANDED ORDERS (CHANGE 30). st_units.amxx publishes the order of each bot that Strategy's commander has given one on an entity
	// of its own, classname st_order (objplan::Order says its fields; docs\BOT_OBJECTIVES.txt 2.7). Read once a second, only while the
	// map is played as Strategy (StratOn). A bot with an order plays it ahead of the plan (CBot::ObjRunTask), whatever
	// tsm_bot_objectives says, and the plan leaves it out; with none it plays the objectives as before. The plugin ends an order
	// (done, released, lapsed, the bot dead) by taking its entity away. Every other mode sees none of it.
	constexpr int CMD_MAX = 128;                      // orders read at once: one a bot
	constexpr float CMD_HURT_GRACE = 1.5f;            // a bot on a move order that was hurt this lately fights back

	struct CmdWorld
	{
		float fNextRead = 0.0f;
		int n = 0;
		objplan::Order order[CMD_MAX];
		int iLogged = 0;
		int iLastSerial[MAX_PLAYERS + 1] = {};       // by edict index: the serial last written to the log
	};

	CmdWorld g_Cmd;

	// The st_order entities, read again.
	void CmdRefresh()
	{
		g_Cmd.n = 0;

		if (!StratOn())
			return;

		edict_t* pEnt = nullptr;

		while ((pEnt = UTIL_FindEntityByClassname(pEnt, "st_order")) != nullptr && g_Cmd.n < CMD_MAX)
		{
			const entvars_t& v = pEnt->v;

			if (v.iuser1 < 1 || v.iuser1 > gpGlobals->maxClients || v.iuser1 > MAX_PLAYERS || !objplan::orderPlayable(v.iuser2))
				continue;

			objplan::Order& o = g_Cmd.order[g_Cmd.n++];

			o = objplan::Order();
			o.slot = v.iuser1;
			o.kind = v.iuser2;
			o.target = v.iuser3;
			o.serial = v.iuser4;
			o.side = v.team;
			o.x = v.origin.x;
			o.y = v.origin.y;
			o.z = v.origin.z;
			o.radius = std::max(0.0f, v.fuser1);
			o.leash = std::max(0.0f, v.fuser2);

			// the first orders of a map, for the log
			if (g_Cmd.iLogged < 60 && g_Cmd.iLastSerial[o.slot] != o.serial)
			{
				g_Cmd.iLogged++;
				g_Cmd.iLastSerial[o.slot] = o.serial;
				UTIL_LogPrintf("[RCBOT CMD] bot %d (side %d) takes order %d (serial %d) at %.0f %.0f %.0f\n", o.slot, o.side, o.kind,
					o.serial, o.x, o.y, o.z);
			}
		}
	}

	// The order a bot plays now, by its edict index: one for it and its side (pev->team); nullptr for none. The clock starts again at
	// each map, so a read due far ahead of it is due now.
	const objplan::Order* CmdOf(const int iIndex)
	{
		if (iIndex < 1 || iIndex > MAX_PLAYERS || iIndex > gpGlobals->maxClients)
			return nullptr;

		if (g_Cmd.fNextRead <= gpGlobals->time || g_Cmd.fNextRead > gpGlobals->time + 2.0f)
		{
			g_Cmd.fNextRead = gpGlobals->time + 1.0f;
			CmdRefresh();
		}

		if (g_Cmd.n == 0)
			return nullptr;

		const edict_t* pBot = INDEXENT(iIndex);

		if (pBot == nullptr || pBot->free)
			return nullptr;

		return objplan::orderFor(g_Cmd.order, g_Cmd.n, iIndex, pBot->v.team);
	}

	// The building an attack order goes for, while it is one the bot's side may shoot: an st_building or an MG Tower's turret of the
	// other side, not a wreck (a barricade too: the commander chose it); nullptr else.
	edict_t* CmdBuilding(const objplan::Order& o)
	{
		if (o.kind != objplan::O_ATTACK || o.target <= gpGlobals->maxClients)
			return nullptr;

		edict_t* pEnt = INDEXENT(o.target);

		if (pEnt == nullptr || pEnt->free)
			return nullptr;

		const char* szClassname = STRING(pEnt->v.classname);

		if (StratIsVehicle(pEnt))
			return StratVehicleIsEnemy(pEnt, o.side) ? pEnt : nullptr;   // the command truck, or any vehicle of the other side (CHANGE 31)

		if (std::strcmp(szClassname, "st_building") != 0 && std::strcmp(szClassname, "turret") != 0)
			return nullptr;

		return StratBuildingIsEnemy(pEnt, o.side, true) ? pEnt : nullptr;
	}

	// Whom the player it follows shoots at (CHANGE 65): its own first target once it sees him; nullptr for nobody
	const edict_t* CmdHelp(const int iIndex)
	{
		const objplan::Order* pCmd = CmdOf(iIndex);
		const int iFoe = pCmd != nullptr ? objplan::orderHelps(*pCmd) : 0;

		if (iFoe < 1 || iFoe >= gpGlobals->maxEntities)
			return nullptr;

		const edict_t* pFoe = INDEXENT(iFoe);

		return pFoe != nullptr && !pFoe->free ? pFoe : nullptr;
	}

	// Whether a bot on its way under a move order looks for no fight: until it is there, or hurt lately
	bool CmdQuiet(const edict_t* pBot)
	{
		if (pBot == nullptr)
			return false;

		const int iIndex = ENTINDEX(const_cast<edict_t*>(pBot));
		const objplan::Order* pCmd = CmdOf(iIndex);

		if (pCmd == nullptr)
			return false;

		const ObjBot& st = g_ObjBot[iIndex];

		return !objplan::orderSeeksFight(objplan::orderShape(*pCmd), st.bHere, gpGlobals->time - st.fHurtTime <= CMD_HURT_GRACE);
	}

	// Whether a bot under an order goes after an enemy it lost sight of: a holder never, a defender within its leash of its point
	bool CmdMayChase(const edict_t* pBot, const edict_t* pEnemy)
	{
		if (pBot == nullptr || pEnemy == nullptr)
			return true;

		const objplan::Order* pCmd = CmdOf(ENTINDEX(const_cast<edict_t*>(pBot)));

		if (pCmd == nullptr)
			return true;

		const Vector vEnemy = EntityOrigin(const_cast<edict_t*>(pEnemy));

		return objplan::orderMayChase(objplan::orderShape(*pCmd), objplan::flatDist(vEnemy.x, vEnemy.y, pCmd->x, pCmd->y));
	}

	// A bot starts again: nothing of the post it had, or the posts it gave up, carries over.
	void ObjForgetBot(const int iIndex)
	{
		if (iIndex < 1 || iIndex > MAX_PLAYERS)
			return;

		g_ObjBot[iIndex] = ObjBot();
	}

	// Gives an objective up for a while, and has the posts planned again.
	void ObjBlock(ObjBot& st, const int iObj, const float fUntil)
	{
		for (int k = 0; k < OBJ_MAX_BLOCKED; k++)
		{
			if (st.iBlockedObj[k] == iObj)
			{
				st.fBlockedUntil[k] = fUntil;
				g_Obj.fNextRead = 0.0f;
				return;
			}
		}

		st.iBlockedObj[st.iNextBlock] = iObj;
		st.fBlockedUntil[st.iNextBlock] = fUntil;
		st.iNextBlock = (st.iNextBlock + 1) % OBJ_MAX_BLOCKED;
		g_Obj.fNextRead = 0.0f;
	}

	bool ObjIsBlocked(const ObjBot& st, const int iObj, const float fNow)
	{
		for (int k = 0; k < OBJ_MAX_BLOCKED; k++)
		{
			if (st.iBlockedObj[k] == iObj && st.fBlockedUntil[k] > fNow)
				return true;
		}

		return false;
	}

	// A waypoint a bot may be sent to: no ladder, lift, jump, crouch, teleport, stunt or other special one (a roamer's goal, RoamGoal,
	// and the stunt and pushable ones, which do something when a bot touches them).
	bool ObjWaypointUsable(const int iWpt)
	{
		const int iNotGoal = W_FL_DELETED | W_FL_LADDER | W_FL_LIFT | W_FL_JUMP | W_FL_CROUCH | W_FL_TELEPORT |
			W_FL_UNREACHABLE | W_FL_AIMING | W_FL_WAIT_FOR_LIFT | W_FL_FLY | W_FL_HUMAN_TOWER | W_FL_OPENS_LATER |
			W_FL_STUNT | W_FL_PUSHABLE;

		return (waypoints[iWpt].flags & iNotGoal) == 0;
	}

	// The waypoint nearest a place: one in line of sight if there is one, else any, and none farther than OBJ_NEAR_WPT_RANGE.
	int ObjNearestWaypoint(const Vector& vPlace)
	{
		int iWpt = WaypointLocations.NearestWaypoint(vPlace, OBJ_NEAR_WPT_RANGE, -1, true, false, true);

		if (iWpt == -1)
			iWpt = WaypointLocations.NearestWaypoint(vPlace, OBJ_NEAR_WPT_RANGE, -1, false, false, true);

		return iWpt;
	}

	// The waypoint nearest an order's mark, however far (CHANGE 63): there are places with none for 2700 units, and a bot sent to one of them
	// asked for no path at all and ran straight at it from where it was, into the wall of its own base.
	int ObjWaypointToward(const Vector& vPlace)
	{
		int iBest = ObjNearestWaypoint(vPlace);

		if (iBest != -1)
			return iBest;

		float fBest = OBJ_TOWARD_RANGE;

		for (int i = 0; i < num_waypoints; i++)
		{
			const float f = ObjWaypointUsable(i) ? (WaypointOrigin(i) - vPlace).Length() : fBest;

			if (f < fBest)
			{
				fBest = f;
				iBest = i;
			}
		}

		return iBest;
	}

	// The waypoints a bot may stand on in the ring around a row's mark: up to OBJ_RING_WPTS of those within fHold across the
	// floor and OBJ_WPT_Z_RANGE of the height of a standing player, the nearest the middle first.
	void ObjFillRingWaypoints(const int iRow, const float fHold)
	{
		const objplan::Obj& o = g_Obj.row[iRow];
		float fBest[OBJ_RING_WPTS] = {};
		int nBest = 0;

		for (int i = 0; i < num_waypoints; i++)
		{
			if (!ObjWaypointUsable(i))
				continue;

			const Vector& vWpt = waypoints[i].origin;
			const float fFlat = objplan::flatDist(vWpt.x, vWpt.y, o.x, o.y);

			if (fFlat > fHold || std::fabs(vWpt.z - (o.z + OBJ_WPT_HEIGHT)) > OBJ_WPT_Z_RANGE)
				continue;

			// kept in order of nearness
			int iAt = nBest;

			while (iAt > 0 && fBest[iAt - 1] > fFlat)
				iAt--;

			if (iAt >= OBJ_RING_WPTS)
				continue;

			const int iLast = std::min(nBest, OBJ_RING_WPTS - 1);

			for (int k = iLast; k > iAt; k--)
			{
				fBest[k] = fBest[k - 1];
				g_Obj.iWpt[iRow][k] = g_Obj.iWpt[iRow][k - 1];
			}

			fBest[iAt] = fFlat;
			g_Obj.iWpt[iRow][iAt] = i;
			nBest = std::min(nBest + 1, OBJ_RING_WPTS);
		}

		g_Obj.nWpt[iRow] = nBest;
	}

	// The entities of one classname, and the row each becomes. A ring is a point of Assault or a zone of the Uplink.
	void ObjAddRing(edict_t* pEnt, const objplan::Mode mode)
	{
		if (g_Obj.nRows >= OBJ_MAX_ROWS)
			return;

		const entvars_t& v = pEnt->v;
		const int iNumber = v.iuser1;

		// iuser2 3: not in play
		if (iNumber < 1 || iNumber > 255 || v.iuser2 == 3)
			return;

		const int iRow = g_Obj.nRows++;
		objplan::Obj& o = g_Obj.row[iRow];

		o = objplan::Obj();
		o.kind = (mode == objplan::MODE_ASSAULT || mode == objplan::MODE_STRATEGY) ? objplan::K_POINT : objplan::K_ZONE;
		o.number = iNumber;
		o.id = static_cast<int>(o.kind) * 256 + iNumber;
		o.owner = v.team;
		o.x = v.origin.x;
		o.y = v.origin.y;
		o.z = v.origin.z - 2.0f;     // the plugins lay a ring just off the floor
		o.radius = v.fuser1;
		o.reach = v.fuser3 > 0.0f ? v.fuser3 : 128.0f;
		o.state = v.iuser2;
		o.taker = v.iuser3;
		o.progress = v.fuser2;
		o.nIn[1] = static_cast<int>(v.vuser1.x + 0.5f);
		o.nIn[2] = static_cast<int>(v.vuser1.y + 0.5f);

		// Strategy's own (CHANGE 29): the sides that may move it now, and its neutral defenders alive inside it
		if (mode == objplan::MODE_STRATEGY)
		{
			o.mayTake = v.iuser4 & objplan::sideBits();
			o.defenders = std::max(0, static_cast<int>(v.fuser4 + 0.5f));
			o.links = static_cast<int>(v.vuser2.x + 0.5f) & objplan::sideBits();   // CHANGE 30

			// more than two sides (CHANGE 48): sides 3 and 4 inside, and whose hold fuser2 is (it then runs from 0 to 1)
			if (objplan::g_sides > 2)
			{
				o.nIn[3] = static_cast<int>(v.vuser1.z + 0.5f);
				o.nIn[4] = objplan::g_sides > 3 ? static_cast<int>(v.vuser2.z + 0.5f) : 0;
				o.holder = static_cast<int>(v.vuser2.y + 0.5f);
			}
		}

		g_Obj.iEdict[iRow] = ENTINDEX(pEnt);
		ObjFillRingWaypoints(iRow, o.radius * OBJ_RING_WPT_SHARE);
		g_Obj.iNearWpt[iRow] = -1;

		// none inside: the nearest to its middle, for the bots to walk the last of the way straight
		if (g_Obj.nWpt[iRow] == 0)
		{
			g_Obj.iNearWpt[iRow] = ObjNearestWaypoint(Vector(o.x, o.y, o.z + OBJ_WPT_HEIGHT));

			if (g_Obj.iNearWpt[iRow] != -1 && ObjWaypointUsable(g_Obj.iNearWpt[iRow]))
			{
				g_Obj.iWpt[iRow][0] = g_Obj.iNearWpt[iRow];
				g_Obj.nWpt[iRow] = 1;
			}
		}
		else
			g_Obj.iNearWpt[iRow] = g_Obj.iWpt[iRow][0];

		o.pathable = g_Obj.nWpt[iRow] > 0;
	}

	// The uplink: where it is, who carries it, and the post it flies home to when dropped.
	void ObjAddUplink(edict_t* pEnt)
	{
		if (g_Obj.nRows >= OBJ_MAX_ROWS)
			return;

		const entvars_t& v = pEnt->v;
		const int iRow = g_Obj.nRows++;
		objplan::Obj& o = g_Obj.row[iRow];

		o = objplan::Obj();
		o.kind = objplan::K_UPLINK;
		o.number = 1;
		o.id = static_cast<int>(o.kind) * 256 + 1;
		o.x = v.origin.x;
		o.y = v.origin.y;
		o.z = v.origin.z;
		o.left = v.fuser2;

		// the carrier is whoever it follows (aiment): that is the plugin's own truth, and iuser2 only echoes it
		if (v.aiment != nullptr && !FNullEnt(v.aiment) && (v.aiment->v.flags & FL_CLIENT))
		{
			o.state = objplan::ST_CARRIED;
			o.carrierSlot = ENTINDEX(v.aiment);
			o.carrierSide = v.aiment->v.team;
		}
		else
			o.state = (v.iuser2 == 3) ? objplan::ST_DROPPED : objplan::ST_HOME;

		g_Obj.iEdict[iRow] = ENTINDEX(pEnt);
		g_Obj.nWpt[iRow] = 0;
		g_Obj.iNearWpt[iRow] = ObjNearestWaypoint(Vector(o.x, o.y, o.z + OBJ_WPT_HEIGHT));
		o.pathable = g_Obj.iNearWpt[iRow] != -1;
	}

	// A flag: whose it is, where it is, who carries it, its pad. The waypoints around it are where a guard stands.
	void ObjAddFlag(edict_t* pEnt)
	{
		if (g_Obj.nRows >= OBJ_MAX_ROWS)
			return;

		const entvars_t& v = pEnt->v;
		const int iSide = v.team;

		if (!objplan::isSide(iSide))
			return;

		const int iRow = g_Obj.nRows++;
		objplan::Obj& o = g_Obj.row[iRow];

		o = objplan::Obj();
		o.kind = objplan::K_FLAG;
		o.number = iSide;
		o.id = static_cast<int>(o.kind) * 256 + iSide;
		o.owner = iSide;
		o.x = v.origin.x;
		o.y = v.origin.y;
		o.z = v.origin.z;
		o.radius = OBJ_GUARD_RADIUS;
		o.reach = OBJ_WPT_Z_RANGE;
		o.left = v.fuser2;
		o.padX = v.vuser1.x;
		o.padY = v.vuser1.y;
		o.padZ = v.vuser1.z;
		o.scoreReady = v.iuser2 == 1;

		if (v.aiment != nullptr && !FNullEnt(v.aiment) && (v.aiment->v.flags & FL_CLIENT))
		{
			o.state = objplan::ST_CARRIED;
			o.carrierSlot = ENTINDEX(v.aiment);
			o.carrierSide = v.aiment->v.team;
		}
		else
			o.state = (v.iuser1 == 2) ? objplan::ST_DROPPED : objplan::ST_HOME;

		g_Obj.iEdict[iRow] = ENTINDEX(pEnt);
		ObjFillRingWaypoints(iRow, OBJ_GUARD_RADIUS * OBJ_RING_WPT_SHARE);
		g_Obj.iNearWpt[iRow] = ObjNearestWaypoint(Vector(o.x, o.y, o.z + OBJ_WPT_HEIGHT));
		o.pathable = g_Obj.iNearWpt[iRow] != -1;
	}

	// The waypoints around a building of Strategy (CHANGE 29): up to OBJ_RING_WPTS of those between ST_BLD_WPT_NEAREST and
	// ST_BLD_WPT_FARTHEST from its box across the floor, and within OBJ_WPT_Z_RANGE of a standing player's height at its foot, the
	// nearest the box first.
	void ObjFillBuildingWaypoints(const int iRow, const edict_t* pEnt)
	{
		const objplan::Obj& o = g_Obj.row[iRow];
		const Vector vMin = pEnt->v.absmin;
		const Vector vMax = pEnt->v.absmax;
		float fBest[OBJ_RING_WPTS] = {};
		int nBest = 0;

		for (int i = 0; i < num_waypoints; i++)
		{
			if (!ObjWaypointUsable(i))
				continue;

			const Vector& vWpt = waypoints[i].origin;

			if (std::fabs(vWpt.z - (o.z + OBJ_WPT_HEIGHT)) > OBJ_WPT_Z_RANGE)
				continue;

			const float dx = std::max(0.0f, std::max(vMin.x - vWpt.x, vWpt.x - vMax.x));
			const float dy = std::max(0.0f, std::max(vMin.y - vWpt.y, vWpt.y - vMax.y));
			const float fOut = std::sqrt(dx * dx + dy * dy);

			if (fOut < ST_BLD_WPT_NEAREST || fOut > ST_BLD_WPT_FARTHEST)
				continue;

			int iAt = nBest;

			while (iAt > 0 && fBest[iAt - 1] > fOut)
				iAt--;

			if (iAt >= OBJ_RING_WPTS)
				continue;

			const int iLast = std::min(nBest, OBJ_RING_WPTS - 1);

			for (int k = iLast; k > iAt; k--)
			{
				fBest[k] = fBest[k - 1];
				g_Obj.iWpt[iRow][k] = g_Obj.iWpt[iRow][k - 1];
			}

			fBest[iAt] = fOut;
			g_Obj.iWpt[iRow][iAt] = i;
			nBest = std::min(nBest + 1, OBJ_RING_WPTS);
		}

		g_Obj.nWpt[iRow] = nBest;
	}

	// A building of Strategy as a row, when it can give a post: a truck or a barracks of either side (the other side attacks it),
	// a frame (its side builds it, and the other attacks a barracks frame), or a finished building of a side that is being hurt
	// (its side defends it). An MG Tower is a turret with kind 5. Every finished building's health is watched as it is read. The
	// barricades are read in a pass of their own, after the rest, so that sixty barricade frames never crowd a barracks out.
	void ObjAddBuilding(edict_t* pEnt, const float fNow, const bool bBarricades)
	{
		const entvars_t& v = pEnt->v;
		const int iSide = v.team;
		int iKind = 0;
		int iState = 0;

		StratKindState(pEnt, iKind, iState);

		if (!objplan::isSide(iSide) || iKind < objplan::BK_TRUCK || iKind > objplan::BK_LAST || iState < objplan::BS_FRAME ||
			iState >= objplan::BS_WRECK || v.takedamage == DAMAGE_NO || pEnt->free || objplan::isBarricade(iKind) != bBarricades)
			return;

		const bool bHurt = iState == objplan::BS_DONE && !objplan::isBarricade(iKind) && StratBuildingHurt(pEnt, fNow);

		const int iBlocks = iKind != objplan::BK_TRUCK ? (v.iuser4 & objplan::sideBits()) : 0;   // (on the truck iuser4 is who may drive it)

		if (iKind != objplan::BK_TRUCK && iKind != objplan::BK_BARRACKS && iState != objplan::BS_FRAME && !bHurt && iBlocks == 0)
			return;

		if (g_Obj.nRows >= OBJ_MAX_ROWS)
			return;

		const int iIndex = ENTINDEX(pEnt);
		const int iRow = g_Obj.nRows++;
		objplan::Obj& o = g_Obj.row[iRow];
		const Vector vHalf = (v.absmax - v.absmin) * 0.5f;

		o = objplan::Obj();
		o.kind = objplan::K_BUILDING;
		o.number = iIndex;
		o.id = objplan::BUILDING_ID_BASE + iIndex;
		o.owner = iSide;
		o.x = (v.absmin.x + v.absmax.x) * 0.5f;
		o.y = (v.absmin.y + v.absmax.y) * 0.5f;
		o.z = v.origin.z;            // st_build stands a building on its foot
		o.radius = std::sqrt(vHalf.x * vHalf.x + vHalf.y * vHalf.y);
		o.reach = OBJ_WPT_Z_RANGE;
		o.bkind = iKind;
		o.bstate = iState;
		o.hurt = bHurt;
		o.zblock = iBlocks;

		g_Obj.iEdict[iRow] = iIndex;
		ObjFillBuildingWaypoints(iRow, pEnt);
		g_Obj.iNearWpt[iRow] = -1;

		if (g_Obj.nWpt[iRow] == 0)
		{
			g_Obj.iNearWpt[iRow] = ObjNearestWaypoint(Vector(o.x, o.y, o.z + OBJ_WPT_HEIGHT));

			if (g_Obj.iNearWpt[iRow] != -1 && ObjWaypointUsable(g_Obj.iNearWpt[iRow]))
			{
				g_Obj.iWpt[iRow][0] = g_Obj.iNearWpt[iRow];
				g_Obj.nWpt[iRow] = 1;
			}
		}
		else
			g_Obj.iNearWpt[iRow] = g_Obj.iWpt[iRow][0];

		o.pathable = g_Obj.nWpt[iRow] > 0;
	}

	// The building a row was read from, if it is still that building: a destroyed one's edict is freed and may be reused.
	edict_t* ObjBuildingEdict(const ObjWorld& world, const int iRow)
	{
		edict_t* pEnt = INDEXENT(world.iEdict[iRow]);

		if (pEnt == nullptr || pEnt->free)
			return nullptr;

		const char* szClassname = STRING(pEnt->v.classname);
		const objplan::Obj& o = world.row[iRow];

		if (StratIsVehicle(pEnt))
			return pEnt->v.team == o.owner && o.bkind == objplan::BK_TRUCK && pEnt->v.iuser1 == objplan::VT_TRUCK ? pEnt : nullptr;

		if (std::strcmp(szClassname, "st_building") != 0 && std::strcmp(szClassname, "turret") != 0)
			return nullptr;

		return pEnt->v.team == o.owner && pEnt->v.iuser1 == o.bkind ? pEnt : nullptr;
	}

	// The row of an objective id, -1 when the map has no such objective now.
	int ObjRowOf(const int iObj)
	{
		for (int i = 0; i < g_Obj.nRows; i++)
		{
			if (g_Obj.row[i].id == iObj)
				return i;
		}

		return -1;
	}

	// The entity an item's row was read from, if it is still that entity: the edict a row came from may be freed, and its slot
	// taken by something else, when the round ends.
	edict_t* ObjItemEdict(const ObjWorld& world, const int iRow)
	{
		edict_t* pEnt = INDEXENT(world.iEdict[iRow]);

		if (pEnt == nullptr || pEnt->free)
			return nullptr;

		const char* szWant = world.row[iRow].kind == objplan::K_UPLINK ? "tsm_uplink" : (world.bStock ? "ts_flag" : "tsm_flag");

		return std::strcmp(STRING(pEnt->v.classname), szWant) == 0 ? pEnt : nullptr;
	}

	// A player by edict index, when he is on the server and alive.
	edict_t* ObjPlayerEdict(const int iSlot)
	{
		if (iSlot < 1 || iSlot > gpGlobals->maxClients)
			return nullptr;

		edict_t* pEnt = INDEXENT(iSlot);

		if (pEnt == nullptr || pEnt->free || !(pEnt->v.flags & FL_CLIENT) || !EntityIsAlive(pEnt))
			return nullptr;

		return pEnt;
	}

	// Asks for a path to a waypoint, as a task in front of the post's own: when the bot gets there, or is done with a fight, the
	// post's task is the front one again and sees where the bot is.
	void ObjAskPath(CBot& bot, ObjBot& st, const int iWpt, const float fNow)
	{
		const CBotTask* pPost = bot.m_Tasks.CurrentTask();

		if (iWpt < 0 || pPost == nullptr)
			return;

		const int iSchedule = pPost->GetScheduleId();

		st.nAsks++;
		st.fNextAsk = fNow + OBJ_ASK_AGAIN;
		st.bWalking = false;

		bot.AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iSchedule, nullptr, iWpt, -1));
	}

	// A player's side: what the plugin stamps in pev->team, or in TS's own capture game, where nothing does, the team number the
	// ScoreInfo message gave him (CHANGE 12). 0 when he has none.
	int ObjSideOf(edict_t* pEnt)
	{
		if (pEnt == nullptr)
			return 0;

		if (g_Obj.bStock)
			return brief::g_Brief.sideOf(ENTINDEX(pEnt));

		return pEnt->v.team;
	}

	// Every bot's post, from the objectives just read and what the bots are doing.
	void ObjPlanAll()
	{
		static objplan::Bot bots[objplan::MAX_BOTS];
		static objplan::Blocked blocked[objplan::MAX_BOTS * OBJ_MAX_BLOCKED];
		static objplan::Assign out[objplan::MAX_BOTS];
		const float fNow = gpGlobals->time;
		int nBots = 0;
		int nBlocked = 0;

		for (int i = 0; i < MAX_PLAYERS && nBots < objplan::MAX_BOTS; i++)
		{
			CBot& bot = gBotGlobals.m_Bots[i];

			if (!bot.IsUsed() || bot.m_iRespawnState != RESPAWN_IDLE || bot.pev == nullptr || !bot.IsAlive())
				continue;

			const int iSide = ObjSideOf(bot.m_pEdict);

			if (!objplan::isSide(iSide))
				continue;

			const int iSlot = i + 1;
			const ObjBot& st = g_ObjBot[iSlot];
			objplan::Bot& b = bots[nBots++];

			b = objplan::Bot();
			b.slot = iSlot;
			b.side = iSide;
			b.x = bot.pev->origin.x;
			b.y = bot.pev->origin.y;
			b.z = bot.pev->origin.z;
			b.planOk = !bot.IsRoamer() && bot.getSquad() == nullptr && !(bot.pev->flags & FL_FROZEN);
			b.busy = bot.m_pEnemy != nullptr || bot.m_Tasks.HasTask(BOT_TASK_NORMAL_ATTACK);
			b.canTake = !g_Obj.bStock || brief::canTakeFlag(bot.pev->maxspeed);
			b.commanded = CmdOf(iSlot) != nullptr;   // CHANGE 30

			if (st.bRunning)
			{
				b.curObj = st.iObj;
				b.curRole = static_cast<objplan::Role>(st.iRole);
				b.curTarget = st.iTarget;
			}

			for (int r = 0; r < g_Obj.nRows; r++)
			{
				const objplan::Obj& o = g_Obj.row[r];

				if (objplan::isCarriable(o) && o.state == objplan::ST_CARRIED && o.carrierSlot == iSlot)
					b.carryingObj = o.id;
			}

			for (int k = 0; k < OBJ_MAX_BLOCKED; k++)
			{
				if (st.iBlockedObj[k] != 0 && st.fBlockedUntil[k] > fNow)
				{
					blocked[nBlocked].slot = iSlot;
					blocked[nBlocked].obj = st.iBlockedObj[k];
					nBlocked++;
				}
			}
		}

		objplan::Params p;

		p.freePct = OBJ_FREE_PCT;
		p.perObj = OBJ_PER_OBJ;
		p.maxNew = g_Obj.bWasOn ? OBJ_MAX_NEW : OBJ_MAX_NEW_AT_START;
		p.seed = g_Obj.uRound;
		p.blocked = blocked;
		p.nBlocked = nBlocked;

		objplan::plan(g_Obj.mode, g_Obj.row, g_Obj.nRows, bots, nBots, p, out);

		for (int i = 0; i < nBots; i++)
			g_Obj.assign[bots[i].slot] = out[i];

		// TS's own capture game: when half of a side carries too much to take a flag, the log says so, once a map
		if (g_Obj.bStock)
		{
			int nSide[objplan::SIDES_MOST + 1] = {};   // (this game has two sides)
			int nHeavy[objplan::SIDES_MOST + 1] = {};

			for (int i = 0; i < nBots; i++)
			{
				nSide[bots[i].side]++;

				if (!bots[i].canTake)
					nHeavy[bots[i].side]++;
			}

			for (int iSide = 1; iSide <= 2; iSide++)
			{
				if (!brief::g_Brief.heavyLogged[iSide] && nSide[iSide] >= 2 && nHeavy[iSide] * 2 >= nSide[iSide])
				{
					brief::g_Brief.heavyLogged[iSide] = true;
					UTIL_LogPrintf("[RCBOT BRIEF] side %d: %d of %d bots carry too much to take a flag (TS asks for 20 free inventory slots) and are not sent for one\n",
						iSide, nHeavy[iSide], nSide[iSide]);
				}
			}
		}
	}

	// Objective play is off: said in the log once, when it was on.
	void ObjSwitchedOff()
	{
		if (g_Obj.bWasOn)
			UTIL_LogPrintf("[RCBOT OBJ] objective play is off\n");

		g_Obj.bWasOn = false;
	}

	// TS's own capture game, the briefcase (CHANGE 12): a flag of the stock game as a row of the plan, the rows of H9's flags. The
	// bases are the two ts_briefcase entities (bot_briefcase.h); a flag lying loose is a ts_flag, its team told by its glow; one
	// carried is where the TSFlag messages say, and no entity.
	void ObjAddBriefFlag(const int iTeam, edict_t* pLoose, const float fNow)
	{
		const brief::Tracker& t = brief::g_Brief;
		const brief::FlagRec& rec = t.flag[iTeam];
		brief::FlagSeen seen;

		seen.present = pLoose != nullptr;
		seen.atBase = seen.present && brief::atBase(pLoose->v.origin.x, pLoose->v.origin.y, t.baseX[iTeam], t.baseY[iTeam],
			t.baseHalfX[iTeam], t.baseHalfY[iTeam]);
		seen.carrierOk = rec.state == objplan::ST_CARRIED && ObjPlayerEdict(rec.carrier) != nullptr;

		const brief::FlagNow now = brief::flagNow(rec, seen, fNow, iTeam, t);

		if (!now.valid || g_Obj.nRows >= OBJ_MAX_ROWS)
			return;

		const int iRow = g_Obj.nRows++;
		objplan::Obj& o = g_Obj.row[iRow];

		o = objplan::Obj();
		o.kind = objplan::K_FLAG;
		o.number = iTeam;
		o.id = static_cast<int>(o.kind) * 256 + iTeam;
		o.owner = iTeam;
		o.radius = OBJ_GUARD_RADIUS;
		o.reach = OBJ_WPT_Z_RANGE;
		o.state = now.state;
		o.left = now.left;

		// its pad is its base, the middle of the brush: the other side's carrier of it scores there by touching the brush
		o.padX = t.baseX[iTeam];
		o.padY = t.baseY[iTeam];
		o.padZ = t.baseZ[iTeam];
		o.padReach = brief::padReach(t.baseHalfX[iTeam], t.baseHalfY[iTeam]);

		// the carrier of the other side's flag scores while his own flag lies at its base
		const brief::FlagRec& mine = t.flag[3 - iTeam];

		o.scoreReady = now.state == objplan::ST_CARRIED && (!mine.seen || mine.state == objplan::ST_HOME);

		edict_t* pCarrier = now.state == objplan::ST_CARRIED ? ObjPlayerEdict(now.carrier) : nullptr;

		if (pCarrier != nullptr)
		{
			o.x = pCarrier->v.origin.x;
			o.y = pCarrier->v.origin.y;
			o.z = pCarrier->v.origin.z;
			o.carrierSlot = now.carrier;
			o.carrierSide = 3 - iTeam;
		}
		else if (now.onEntity)
		{
			o.x = pLoose->v.origin.x;
			o.y = pLoose->v.origin.y;
			o.z = pLoose->v.origin.z;
		}
		else
		{
			o.x = t.baseX[iTeam];
			o.y = t.baseY[iTeam];
			o.z = t.baseZ[iTeam];
		}

		g_Obj.iEdict[iRow] = now.onEntity ? ENTINDEX(pLoose) : 0;
		ObjFillRingWaypoints(iRow, OBJ_GUARD_RADIUS * OBJ_RING_WPT_SHARE);
		g_Obj.iNearWpt[iRow] = ObjNearestWaypoint(Vector(o.x, o.y, o.z + OBJ_WPT_HEIGHT));

		// a flag between a capture, or a return, and its base seeding it again has nothing to walk onto
		o.pathable = now.state == objplan::ST_CARRIED || (now.onEntity && g_Obj.iNearWpt[iRow] != -1);
	}

	// Finds the two bases of the map once, and says what is not played. The map's own key ownerteam names each base's team.
	void ObjFindBases(const float fNow)
	{
		brief::Tracker& t = brief::g_Brief;

		t.nextScan = fNow + 10.0f;

		edict_t* pBase[3] = { nullptr, nullptr, nullptr };
		int iOwner[3] = { -1, -1, -1 };
		int nBases = 0;
		edict_t* pEnt = nullptr;

		while ((pEnt = UTIL_FindEntityByClassname(pEnt, "ts_briefcase")) != nullptr)
		{
			if (nBases < 3)
			{
				pBase[nBases] = pEnt;
				iOwner[nBases] = t.ownerOf(ENTINDEX(pEnt));
			}

			nBases++;
		}

		if (nBases == 0)
			return;

		if (!brief::layoutSupported(iOwner, nBases))
		{
			if (!t.layoutLogged)
			{
				t.layoutLogged = true;
				UTIL_LogPrintf("[RCBOT BRIEF] %d briefcase(s), owners %d %d %d: only one base for each of two teams is played\n",
					nBases, iOwner[0], iOwner[1], iOwner[2]);
			}

			return;
		}

		for (int k = 0; k < 2; k++)
		{
			const int iTeam = iOwner[k];
			const entvars_t& v = pBase[k]->v;
			const Vector vMiddle = (v.absmin + v.absmax) * 0.5f;
			TraceResult tr;

			// the floor under the middle of the brush, which is where the base's flag falls to
			UTIL_TraceLine(vMiddle, vMiddle - Vector(0.0f, 0.0f, 2048.0f), ignore_monsters, nullptr, &tr);

			t.baseX[iTeam] = vMiddle.x;
			t.baseY[iTeam] = vMiddle.y;
			t.baseZ[iTeam] = tr.fStartSolid ? v.absmin.z : tr.vecEndPos.z;
			t.baseHalfX[iTeam] = 0.5f * (v.absmax.x - v.absmin.x);
			t.baseHalfY[iTeam] = 0.5f * (v.absmax.y - v.absmin.y);
		}

		t.layoutOk = true;
		UTIL_LogPrintf("[RCBOT BRIEF] capture game: base of team 1 at %.0f %.0f %.0f, of team 2 at %.0f %.0f %.0f\n",
			t.baseX[1], t.baseY[1], t.baseZ[1], t.baseX[2], t.baseY[2], t.baseZ[2]);
	}

	// TS's own capture game, a map of two bases (the ctb_ and ctf_ maps), read from what the game exposes of it. Returns whether
	// it is played here, with the rows and the posts worked out; false leaves the plugins' objectives to ObjRefresh.
	//   tsm_enabled              above 0: ts_matchmode's match mode runs the map, and its plugins' entities are read instead. A
	//                            cvar that does not exist is 0
	//   tsm_bot_stockobjectives  0: the bots fight as before. Default 1, registered by ts_matchmode; a server without the
	//                            plugin plays it
	//   tsrp_roambots_active     1: citizens walk, whatever else is on the map
	bool BriefRefresh()
	{
		const cvar_t* pEnabled = CVAR_GET_POINTER("tsm_enabled");

		if (pEnabled != nullptr && pEnabled->value > 0.0f)
			return false;

		const cvar_t* pSwitch = CVAR_GET_POINTER("tsm_bot_stockobjectives");

		if (pSwitch != nullptr && pSwitch->value <= 0.0f)
			return false;

		if (CVAR_GET_FLOAT("tsrp_roambots_active") > 0.0f)
			return false;

		brief::Tracker& t = brief::g_Brief;
		const float fNow = gpGlobals->time;

		// the clock starts again at each map, so a scan due far ahead of it is due now
		if (!t.layoutOk && (fNow >= t.nextScan || t.nextScan > fNow + 11.0f))
			ObjFindBases(fNow);

		if (!t.layoutOk)
			return false;

		g_Obj.mode = objplan::MODE_CTF;
		g_Obj.bStock = true;

		// the flags that lie loose, by team: a ts_flag glows in its team's colour
		edict_t* pLoose[3] = { nullptr, nullptr, nullptr };
		edict_t* pEnt = nullptr;

		while ((pEnt = UTIL_FindEntityByClassname(pEnt, "ts_flag")) != nullptr)
		{
			if (pEnt->v.flags & FL_KILLME)
				continue;

			const int iTeam = brief::teamOfColor(pEnt->v.rendercolor.x, pEnt->v.rendercolor.y, pEnt->v.rendercolor.z);

			if (iTeam != 0 && pLoose[iTeam] == nullptr)
				pLoose[iTeam] = pEnt;
		}

		for (int iTeam = 1; iTeam <= 2; iTeam++)
			ObjAddBriefFlag(iTeam, pLoose[iTeam], fNow);

		g_Obj.bOn = true;

		// the bots left free are chosen again for each map
		if (!g_Obj.bWasOn)
		{
			g_Obj.uRound++;
			UTIL_LogPrintf("[RCBOT OBJ] objective play is on: TS's capture game, %d flag(s) read\n", g_Obj.nRows);
		}

		ObjPlanAll();
		g_Obj.bWasOn = true;

		return true;
	}

	// Reads the settings and the objectives and plans the posts. The tsm_ settings belong to ts_matchmode and its mode plugins:
	//   tsm_enabled          0: no match mode, no objectives
	//   tsm_bot_objectives   1: the bots play the objectives of the mode. A cvar that does not exist, as with a plugin that
	//                        does not publish them, is 0
	//   tsm_pres_mode        the mode the map is claimed for: "assault", "uplink" or "ctf"
	//   tsm_cf_pad_radius    how near its pad a flag carrier must be to score
	void ObjRefresh()
	{
		g_Obj.bOn = false;
		g_Obj.bStock = false;
		g_Obj.mode = objplan::MODE_NONE;
		g_Obj.nRows = 0;
		g_Obj.iStarts = 0;

		for (objplan::Assign& a : g_Obj.assign)
			a = objplan::Assign();

		if (!gBotGlobals.IsMod(MOD_TS))
			return;

		// TS's own capture game has no plugin to read
		if (BriefRefresh())
			return;

		g_Obj.bStock = false;
		g_Obj.mode = objplan::MODE_NONE;
		g_Obj.nRows = 0;

		const cvar_t* pEnabled = CVAR_GET_POINTER("tsm_enabled");
		const cvar_t* pSwitch = CVAR_GET_POINTER("tsm_bot_objectives");

		if (pEnabled == nullptr || pEnabled->value <= 0.0f || pSwitch == nullptr || pSwitch->value <= 0.0f)
		{
			ObjSwitchedOff();
			return;
		}

		// citizens walk and pause, whatever else is on the map
		if (CVAR_GET_FLOAT("tsrp_roambots_active") > 0.0f)
		{
			ObjSwitchedOff();
			return;
		}

		StratOn();   // reads how many sides fight, before anything here asks (CHANGE 48)

		const char* szMode = CVAR_GET_STRING("tsm_pres_mode");

		if (szMode == nullptr)
			szMode = "";

		if (std::strcmp(szMode, "assault") == 0)
			g_Obj.mode = objplan::MODE_ASSAULT;
		else if (std::strcmp(szMode, "uplink") == 0)
			g_Obj.mode = objplan::MODE_UPLINK;
		else if (std::strcmp(szMode, "ctf") == 0)
			g_Obj.mode = objplan::MODE_CTF;
		else if (std::strcmp(szMode, "strategy") == 0)
			g_Obj.mode = objplan::MODE_STRATEGY;   // CHANGE 29

		const float fPad = CVAR_GET_FLOAT("tsm_cf_pad_radius");

		g_Obj.fPadRadius = fPad > 0.0f ? fPad : 72.0f;

		edict_t* pEnt = nullptr;

		if (g_Obj.mode == objplan::MODE_ASSAULT || g_Obj.mode == objplan::MODE_UPLINK || g_Obj.mode == objplan::MODE_STRATEGY)
		{
			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "tsm_cap")) != nullptr)
				ObjAddRing(pEnt, g_Obj.mode);
		}

		// Strategy's buildings, while a zone is in play (the match is live): an st_building, or a turret that is an MG Tower
		if (g_Obj.mode == objplan::MODE_STRATEGY && g_Obj.nRows > 0)
		{
			const float fNow = gpGlobals->time;

			pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "st_building")) != nullptr)
				ObjAddBuilding(pEnt, fNow, false);

			// the command truck from M3: reTS's h9_veh_truck (CHANGE 31)
			pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "h9_veh_truck")) != nullptr)
				ObjAddBuilding(pEnt, fNow, false);

			pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "turret")) != nullptr)
			{
				if (pEnt->v.iuser1 == objplan::BK_TOWER)
					ObjAddBuilding(pEnt, fNow, false);
			}

			pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "st_building")) != nullptr)
				ObjAddBuilding(pEnt, fNow, true);
		}

		if (g_Obj.mode == objplan::MODE_UPLINK)
		{
			pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "tsm_uplink")) != nullptr)
				ObjAddUplink(pEnt);
		}

		if (g_Obj.mode == objplan::MODE_CTF)
		{
			pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "tsm_flag")) != nullptr)
				ObjAddFlag(pEnt);
		}

		// no ring in play and no thing to carry: the round is not live
		g_Obj.bOn = g_Obj.nRows > 0;

		if (!g_Obj.bOn)
		{
			ObjSwitchedOff();
			return;
		}

		// the bots left free are chosen again for each round
		if (!g_Obj.bWasOn)
		{
			g_Obj.uRound++;
			UTIL_LogPrintf("[RCBOT OBJ] objective play is on: mode %d, %d objective(s)\n", static_cast<int>(g_Obj.mode), g_Obj.nRows);
		}

		ObjPlanAll();
		g_Obj.bWasOn = true;
	}

	// WAYPOINTS SOMETHING STANDS ON (CHANGE 42). A building put up on a waypoint, or a vehicle parked on it, is solid: a bot sent there walks into it
	// for good. Every 5 s such a waypoint gets rcbot's own flag "unreachable", which every search leaves out, and loses it when the way is free
	// again. A flag the map's file set itself is left alone. Only while rcbot_st_wptfree is 1.
	struct WptUnder
	{
		bool bMine[MAX_WAYPOINTS] = {};
		int iVeh[64] = {};             // vehicles at the last look, and where: one that moved is not parked
		Vector vVeh[64];
		int nVeh = 0;
		int nNow = 0;
		float fNext = 0.0f;
	};

	WptUnder g_Under;

	// The boxes of the buildings and parked vehicles as of the last look: what a bot walks round (CHANGE 63)
	Vector g_vUnderLow[256], g_vUnderHigh[256];
	int g_nUnderBoxes = 0;

	void WptsUnder(const bool bOn, const bool bFlags)
	{
		const float fNow = gpGlobals->time;

		if (g_Under.fNext > fNow + 6.0f)
			g_Under = WptUnder();      // a new map: its waypoints were read anew

		if (g_Under.fNext > fNow || (!bOn && g_Under.nNow == 0))
			return;

		g_Under.fNext = fNow + 5.0f;

		Vector* const vLow = g_vUnderLow;
		Vector* const vHigh = g_vUnderHigh;
		int& nBoxes = g_nUnderBoxes;
		int iVeh[64];
		Vector vVeh[64];
		int nVeh = 0;

		nBoxes = 0;

		const auto add = [&](const edict_t* pEnt)
		{
			if (nBoxes < 256 && (pEnt->v.solid == SOLID_BBOX || pEnt->v.solid == SOLID_BSP || pEnt->v.solid == SOLID_SLIDEBOX))
			{
				vLow[nBoxes] = pEnt->v.absmin;
				vHigh[nBoxes++] = pEnt->v.absmax;
			}
		};

		if (bOn)
		{
			edict_t* pEnt = nullptr;

			while ((pEnt = UTIL_FindEntityByClassname(pEnt, "st_building")) != nullptr)
				add(pEnt);

			static const char* const szVehicles[] = { "h9_veh_truck", "h9_veh_tank", "h9_veh_apc", "h9_veh_buggy", "h9_veh_arty", "h9_veh_supply",
				"h9_veh_heli", "h9_veh_gunship", "h9_veh_vtol" };   // one that flies is not where it was (CHANGE 43)

			for (const char* szVehicle : szVehicles)
			{
				pEnt = nullptr;

				while (nVeh < 64 && (pEnt = UTIL_FindEntityByClassname(pEnt, szVehicle)) != nullptr)
				{
					iVeh[nVeh] = ENTINDEX(pEnt);
					vVeh[nVeh] = pEnt->v.origin;

					for (int i = 0; i < g_Under.nVeh; i++)
					{
						if (g_Under.iVeh[i] == iVeh[nVeh] && (g_Under.vVeh[i] - vVeh[nVeh]).Length() < 8.0f)
						{
							add(pEnt);
							break;
						}
					}

					nVeh++;
				}
			}
		}

		g_Under.nVeh = nVeh;

		for (int i = 0; i < nVeh; i++)
		{
			g_Under.iVeh[i] = iVeh[i];
			g_Under.vVeh[i] = vVeh[i];
		}

		const int nWas = g_Under.nNow;

		g_Under.nNow = 0;

		for (int w = 0; w < num_waypoints && w < MAX_WAYPOINTS; w++)
		{
			bool bIn = false;

			if (bFlags && !(waypoints[w].flags & W_FL_DELETED))
			{
				const Vector& v = waypoints[w].origin;

				// a man's own half width beside it; what he can stand on or walk under is no hindrance
				for (int i = 0; i < nBoxes && !bIn; i++)
				{
					bIn = v.x > vLow[i].x - 14.0f && v.x < vHigh[i].x + 14.0f && v.y > vLow[i].y - 14.0f && v.y < vHigh[i].y + 14.0f &&
						v.z - 16.0f < vHigh[i].z && v.z + 32.0f > vLow[i].z;
				}
			}

			if (bIn && !g_Under.bMine[w] && !(waypoints[w].flags & W_FL_UNREACHABLE))
			{
				g_Under.bMine[w] = true;
				waypoints[w].flags |= W_FL_UNREACHABLE;
			}
			else if (!bIn && g_Under.bMine[w])
			{
				g_Under.bMine[w] = false;
				waypoints[w].flags &= ~W_FL_UNREACHABLE;
			}

			g_Under.nNow += g_Under.bMine[w];
		}

		if (g_Under.nNow != nWas)
			UTIL_LogPrintf("[RCBOT WPT] %d waypoints lie in a building or a parked vehicle and are left out (%d boxes)\n", g_Under.nNow, nBoxes);
	}

	// The objectives and posts as of the last second. The clock starts again at each map, so a read due far ahead of it is due now.
	const ObjWorld& ObjNow()
	{
		if (g_Obj.fNextRead <= gpGlobals->time || g_Obj.fNextRead > gpGlobals->time + 2.0f)
		{
			g_Obj.fNextRead = gpGlobals->time + OBJ_REFRESH_EVERY;
			ObjRefresh();
			const bool bFree = CVAR_GET_FLOAT("rcbot_st_wptfree") > 0.0f;

			WptsUnder(StratOn() && (bFree || CVAR_GET_FLOAT("rcbot_st_detour") > 0.0f), bFree);
		}

		return g_Obj;
	}

	// Whether two players are on different sides of TS's own capture game: 1 yes, 0 no, -1 when the game is not played here or
	// a side is not known, and the stock rule decides (CHANGE 12). A bot has no team number but the one the scoreboard gave it,
	// and stock rcbot takes everyone for an enemy where the plugin stamps no pev->team.
	int BriefEnemies(edict_t* pA, edict_t* pB)
	{
		if (!ObjNow().bStock)
			return -1;

		const int iA = brief::g_Brief.sideOf(ENTINDEX(pA));
		const int iB = brief::g_Brief.sideOf(ENTINDEX(pB));

		if (iA == 0 || iB == 0)
			return -1;

		return iA != iB ? 1 : 0;
	}
}

// Science and Industry
extern bot_research_t g_Researched[2][NUM_RESEARCH_OPTIONS];

// safe - freeing... ??
// shove in the POINTER to the pointer to free, so we can (nullify)
// not used yet (I'm scared :P)
// it works though...
void safefree(void** p)
{
	if (!p)
		return;
	if (!*p)
		return;
	std::free(*p);

	// nullify freed pointer
	*p = nullptr;
}

// BOT CLASS FUNCTIONS
//

// sets bots edict to pEdict, sets pev etc, sets-up so it can work :p
void CBot::SetEdict(edict_t* pSetEdict)
{
	if (pSetEdict == nullptr)
	{
		// initialising bot? / problem?
		// reset pev etc
		m_pEdict = nullptr;
		pev = nullptr;

		m_iRespawnState = RESPAWN_NEED_TO_RESPAWN;
	}
	else
	{
		m_pEdict = pSetEdict;
		pev = &m_pEdict->v;
		pev->flags |= FL_FAKECLIENT;
	}
}

// Commanding can be done when NS 3 is out maybe
// (use hotkeys?)
void CBot::BotCommand()
// Commanding not yet complete
{
	//	static bool s_bIssueCommand;
	//	static Vector s_vCommandOrigin;
	//	static edict_t *iPlayerToSelect;
	/*
	typedef struct usercmd_s
{
	short	lerp_msec;      // Interpolation time on client
	byte	msec;           // Duration in ms of command
	vec3_t	viewangles;     // Command view angles.

// intended velocities
	float	forwardmove;    // Forward velocity.
	float	sidemove;       // Sideways velocity.
	float	upmove;         // Upward velocity.
	byte	lightlevel;     // Light level at spot where we are standing.
	unsigned short  buttons;  // Attack buttons
	byte    impulse;          // Impulse command issued.
	byte	weaponselect;	// Current weapon id

// Experimental player impact stuff.
	int		impact_index;
	vec3_t	impact_position;
} usercmd_t;
*/
//usercmd_t pCommandMove;

	// this function is not used yet.. dont even know if it works!!

	pev->impulse = 0;
	pev->button = 0;

	m_CurrentTask = m_Tasks.CurrentTask();

	if (m_fHoldAttackTime > gpGlobals->time)
		PrimaryAttack();

	if (m_CurrentTask)
	{
		int iScheduleId;
		switch (m_CurrentTask->Task())
		{
		case BOT_COMMAND_TASK_MOVE_TO_VECTOR:
		{
			Vector vMoveTo = m_CurrentTask->TaskVector();

			SET_ORIGIN(m_pEdict, vMoveTo);

			//pev->flags &= ~FL_ONGROUND;
			//pev->origin.x = vMoveTo.x;
			//pev->origin.y = vMoveTo.y;

			m_Tasks.FinishedCurrentTask();
		}
		break;
		case BOT_COMMAND_TASK_SELECT_POINT:
		{
			PrimaryAttack();

			m_Tasks.FinishedCurrentTask();
		}
		break;
		case BOT_COMMAND_TASK_SELECT_AREA:
		{
			const float fRange = m_CurrentTask->TaskFloat();

			Vector vOrigin = m_CurrentTask->TaskVector();
			vOrigin.z = pev->origin.z;

			Vector vMinOrigin = vOrigin;
			vMinOrigin.x -= fRange;
			vMinOrigin.y -= fRange;

			Vector vMaxOrigin = vOrigin;
			vMaxOrigin.x += fRange;
			vMaxOrigin.y += fRange;

			iScheduleId = m_CurrentTask->GetScheduleId();

			m_Tasks.FinishedCurrentTask();

			m_fHoldAttackTime = gpGlobals->time + 1.0f;

			AddPriorityTask(CBotTask(BOT_COMMAND_TASK_MOVE_TO_VECTOR, iScheduleId, nullptr, 0, 0, vMinOrigin));
			AddPriorityTask(CBotTask(BOT_COMMAND_TASK_SELECT_POINT, iScheduleId));
			AddPriorityTask(CBotTask(BOT_COMMAND_TASK_MOVE_TO_VECTOR, iScheduleId, nullptr, 0, 0, vMaxOrigin));
			AddPriorityTask(CBotTask(BOT_COMMAND_TASK_SELECT_POINT, iScheduleId));
		}
		break;
		case BOT_COMMAND_TASK_BUILD_OBJECT:
		{
			Impulse(m_CurrentTask->TaskInt());

			iScheduleId = m_CurrentTask->GetScheduleId();

			m_Tasks.FinishedCurrentTask();

			AddPriorityTask(CBotTask(BOT_COMMAND_TASK_MOVE_TO_VECTOR, iScheduleId, nullptr, 0, 0, m_CurrentTask->TaskVector()));
			AddPriorityTask(CBotTask(BOT_COMMAND_TASK_ISSUE_COMMAND, iScheduleId, nullptr, 0, 0, m_CurrentTask->TaskVector()));
		}
		break;
		case BOT_COMMAND_TASK_ISSUE_COMMAND:
		{
			SecondaryAttack();

			m_Tasks.FinishedCurrentTask();
		}
		break;
		case BOT_TASK_WAIT:
		{
			// let go of buttons & impulse
			pev->button = 0;
			pev->impulse = 0;
			m_Tasks.FinishedCurrentTask();
		}
		break;
		default:
			break;
		}
	}
	else
	{
		static CStructures pBases;

		if (m_bCommInit)
		{
			pBases.FreeLocalMemory();

			m_bCommInit = false;
		}
		else
		{
			int iUnderAttackPriority;

			//			edict_t *pNewbuilding = BotFunc_NS_MarineBuild();

			pBases.Tick(&iUnderAttackPriority);
		}

		// Not got certain buildings built yet......?

		// find out from setTech net message(s) ...??? what happened to em?
	}
}

bool CBot::FacingIdeal() const
{
	// looking within "2.0" degrees of target?
	return std::fabs(UTIL_AngleDiff(pev->ideal_yaw, pev->v_angle.y)) < 2.0f &&
		std::fabs(UTIL_AngleDiff(pev->idealpitch, pev->v_angle.x)) < 2.0f;
}

// get distance between edict1 and edict2
float BotFunc_DistanceBetweenEdicts(const edict_t* pEdict1, const edict_t* pEdict2)
{
	return (pEdict1->v.origin - pEdict2->v.origin).Length();
}

bool CBot::IsInVisibleList(edict_t* pEntity) const
{
	return m_pVisibles->isVisible(ENTINDEX(pEntity));
}

void CBot::BotEvent_Leaving()
{
	BotChat(BOT_CHAT_LEAVEGAME, nullptr, true);
}

void CBot::BotEvent_TaskFail() const
{
	if (m_CurrentTask && gBotGlobals.IsDebugLevelOn(BOT_DEBUG_THINK_LEVEL))
	{
		DebugMessage(BOT_DEBUG_THINK_LEVEL, gBotGlobals.m_pListenServerEdict, 0,
			R"(%s failed task "%s" part of schedule "%s")", m_szBotName,
			m_CurrentTask->getTaskDescription(), m_CurrentTask->getScheduleDescription());
	}
}

void CBot::BotEvent_TaskComplete() const
{
	if (m_CurrentTask && gBotGlobals.IsDebugLevelOn(BOT_DEBUG_THINK_LEVEL))
	{
		DebugMessage(BOT_DEBUG_THINK_LEVEL, gBotGlobals.m_pListenServerEdict, 0,
			R"(%s finished task "%s" part of schedule "%s")", m_szBotName,
			m_CurrentTask->getTaskDescription(), m_CurrentTask->getScheduleDescription());
	}
}

void CBot::BotEvent_HearTeammateDie(edict_t* pInfo)
{
	if (!m_pEnemy)
		AddPriorityTask(CBotTask(BOT_TASK_FACE_EDICT, 0, pInfo, 0, 1.0f));
}

void CBot::BotEvent_SeeTeammateDie(edict_t* pInfo, edict_t* pExtInfo)
{
	const CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(pInfo);
	const CClient* pExtClient = gBotGlobals.m_Clients.GetClientByEdict(pExtInfo);

	// Can I see the guy that killed my teammate?
	if (IsInVisibleList(pExtInfo))
	{
		// is it an enemy?
		if (IsEnemy(pExtInfo))
		{
			// Attack the enemy
			m_pEnemy = pExtInfo;   // the killer; it was the dead team-mate (CHANGE 56)
			AddPriorityTask(CBotTask(BOT_TASK_NORMAL_ATTACK, m_Tasks.GetNewScheduleId(), pExtInfo));
		}
		// team kill
		else
		{
			// like the team mate
			if (m_Profile.m_Rep.GetClientRep(pClient) > BOT_MID_REP)
			{
				const int iRep = m_Profile.m_Rep.GetClientRep(pExtClient);

				// like the team killer less
				if (BotFunc_DecreaseRep(iRep))
				{
					m_Profile.m_Rep.DecreaseRep(pExtClient->GetPlayerRepId());
					//BotChat(BOT_CHAT_KILLED,pInfo);
				}
			}
		}
	}
	else
	{
		// cant see the enemy, remember it.
		RememberPosition(EntityOrigin(pExtInfo), pExtInfo, BOT_REMEMBER_LOST_ENEMY);
	}
}

void CBot::BotEvent_KillSelf()
{
	if (RANDOM_LONG(0, 100) < gBotGlobals.m_iBotChatPercent)
	{
		// I like a lot of people on the server so lets laugh
		if (m_Profile.m_Rep.AverageRepOnServer() >= BOT_MID_REP)
		{
			BotChat(BOT_CHAT_LAUGH);
			havingFun();
		}
		else // I don't think laughing would help my esteem... curse!
		{
			BotChat(BOT_CHAT_KILLED);
			gettingBored();
		}
	}
}

void CBot::BotEvent_SeePlayerDie(edict_t* pInfo, edict_t* pExtInfo)
{
	const CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(pInfo);
	const CClient* pExtClient = gBotGlobals.m_Clients.GetClientByEdict(pExtInfo);

	if (!pClient || !pExtClient)
		return;

	const int iRep = m_Profile.m_Rep.GetClientRep(pExtClient);

	// dont like this player much
	if (m_Profile.m_Rep.GetClientRep(pClient) < BOT_MID_REP)
	{
		if (BotFunc_IncreaseRep(iRep, BotFunc_DistanceBetweenEdicts(pInfo, pExtInfo), static_cast<float>(m_Profile.m_iSkill)))
		{
			m_Profile.m_Rep.IncreaseRep(pExtClient->GetPlayerRepId());
			BotChat(BOT_CHAT_LAUGH, pInfo);
			havingFun();
		}
	}
	// like this player a bit
	else if (m_Profile.m_Rep.GetClientRep(pClient) > BOT_MID_REP)
	{
		// decrease rep upon killer
		if (BotFunc_DecreaseRep(iRep, BotFunc_DistanceBetweenEdicts(pInfo, pExtInfo), static_cast<float>(m_Profile.m_iSkill)))
		{
			m_Profile.m_Rep.DecreaseRep(pExtClient->GetPlayerRepId());
			BotChat(BOT_CHAT_LAUGH, pInfo);
			havingFun();
		}
	}
}

void CBot::BotEvent_SeeEnemyKill(edict_t* pInfo, edict_t* pExtInfo)
{
	const CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(pInfo);
	const CClient* pExtClient = gBotGlobals.m_Clients.GetClientByEdict(pExtInfo);

	// saw an enemy kill another player or one of my team
	// attack this guy

	if (IsEnemy(pInfo))
	{
		m_pEnemy = pInfo;
		AddPriorityTask(CBotTask(BOT_TASK_NORMAL_ATTACK, m_Tasks.GetNewScheduleId(), pInfo));
	}

	if (!pClient || !pExtClient)
		return;

	const int iRep = m_Profile.m_Rep.GetClientRep(pExtClient);

	if (m_Profile.m_Rep.GetClientRep(pClient) > BOT_MID_REP)
	{
		// enemy killed a player i liked
		if (BotFunc_DecreaseRep(iRep))
		{
			m_Profile.m_Rep.DecreaseRep(pExtClient->GetPlayerRepId());
			gettingBored();
		}
	}
}

void CBot::BotEvent_Kill(edict_t* pInfo)
{
	const CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(pInfo);

	// make bot taunt or something
	m_pKilledEdict = pInfo;

	if (RANDOM_LONG(0, 100) < gBotGlobals.m_iBotChatPercent)
	{
		BotChat(BOT_CHAT_KILLS, pInfo);

		havingFun();
	}
	else
	{
		if (m_fNextUseSayMessage < gpGlobals->time)
		{
			m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(10, 20);

			switch (gBotGlobals.m_iCurrentMod)
			{
			case MOD_BUMPERCARS:
				pev->impulse = 108; // taunt message
				break;
			case MOD_NS:
				if (IsAlien())
					pev->impulse = SAYING_1;
				else if (IsMarine())
					pev->impulse = SAYING_3;
				break;
			}
		}
	}

	if (m_pKilledEdict && pClient && m_Profile.m_Rep.GetClientRep(pClient) < BOT_MID_REP)
	{
		const int iRep = m_Profile.m_Rep.GetClientRep(pClient);
		// killed a player i didn't like, are we even?

		// if i got him (by making him want to decrease his rep)
		if (BotFunc_IncreaseRep(iRep, DistanceFromEdict(m_pKilledEdict), static_cast<float>(m_Profile.m_iSkill)))
		{
			m_Profile.m_Rep.IncreaseRep(pClient->GetPlayerRepId());
		}
	}
}

void CBot::BotEvent_Died(edict_t* pInfo)
{
	m_pKillerEdict = pInfo;
	gettingBored(); // argh why did i put this in

	if (gBotGlobals.IsNS() && IsGorge())
	{
		// if bot is a gorge, try ignoring part of the path ..
		// as it can dodge areas where it died next time.
		if (m_iCurrentWaypointIndex != -1 && m_iPrevWaypointIndex != -1)
		{
			PATH* pPath = BotNavigate_FindPathFromTo(m_iPrevWaypointIndex, m_iCurrentWaypointIndex, GetTeam());

			if (pPath)
				m_stFailedPaths.AddFailedPath(pPath);
		}
	}

	if (gBotGlobals.IsMod(MOD_GEARBOX))
	{
		if (m_bHasFlag && m_pFlag)
		{
			RememberPosition(m_pFlag->v.origin, nullptr);
			m_seenFlagPos.SetVector(m_pFlag->v.origin);
		}
	}

	// got killed off someone
	if (m_pKillerEdict)
	{
		// chat to the guy
		if (RANDOM_LONG(0, 100) < gBotGlobals.m_iBotChatPercent)
			BotChat(BOT_CHAT_KILLED, pInfo);

		const CClient* pKillerClient = gBotGlobals.m_Clients.GetClientByEdict(m_pKillerEdict);

		if (pKillerClient)
		{
			if (m_pKillerEdict->v.team != 0 && m_pKillerEdict->v.team == pev->team)
			{
				m_Profile.m_Rep.DecreaseRep(pKillerClient->GetPlayerRepId());
			}
			else
			{
				if (m_pKillerEdict != m_pEdict)
				{
					const int iRep = m_Profile.m_Rep.GetClientRep(pKillerClient);
					if (BotFunc_DecreaseRep(iRep, DistanceFromEdict(m_pKillerEdict), static_cast<float>(m_Profile.m_iSkill)))
					{
						m_Profile.m_Rep.DecreaseRep(pKillerClient->GetPlayerRepId());
					}
				}
			}
		}
	}
}

void CBot::BotEvent(const eBotEvent iEvent, edict_t* pInfo, edict_t* pExtInfo, float* pFloatInfo)
// a type of event happens on the bot
{
	switch (iEvent)
	{
	case BOT_EVENT_LEAVING:
		BotEvent_Leaving();
		break;
	case BOT_EVENT_FAIL_TASK:
		BotEvent_TaskFail();
		break;
	case BOT_EVENT_COMPLETE_TASK:
		BotEvent_TaskComplete();
		break;
	case BOT_EVENT_HEAR_TEAMMATE_DIE:
		BotEvent_HearTeammateDie(pInfo);
		break;
	case BOT_EVENT_SEE_TEAMMATE_DIE:
		BotEvent_SeeTeammateDie(pInfo, pExtInfo);
		break;
	case BOT_EVENT_KILL_SELF:
		BotEvent_KillSelf();
		break;
	case BOT_EVENT_SEE_PLAYER_DIE:
	case BOT_EVENT_SEE_ENEMY_DIE:
		BotEvent_SeePlayerDie(pInfo, pExtInfo);
		break;
	case BOT_EVENT_SEE_TEAMMATE_KILL:
		break;
	case BOT_EVENT_SEE_ENEMY_KILL:
		BotEvent_SeeEnemyKill(pInfo, pExtInfo);
		break;
	case BOT_EVENT_KILL:
		BotEvent_Kill(pInfo);
		break;
	case BOT_EVENT_DIED:
		BotEvent_Died(pInfo);
		break;
	case BOT_EVENT_HURT:
		// got hurt
		m_pHurtEdict = pInfo;
		break;
	default:
		break;
	}
}

bool BotFunc_IncreaseRep(const int iRep, const float fInfo, const float fSkill)
// Basically More chance of increasing rep if current
// rep is good.
{
	if (iRep == -1)
		return false;

	return !BotFunc_DecreaseRep(iRep, fInfo, fSkill);//( RANDOM_LONG(0,100) <= (iRep*10) );
}

bool BotFunc_DecreaseRep(const int iRep, float fInfo, const float fSkill)
// more chance of decreasing rep if current rep
// is bad.
// input the distance of enemy
{
	if (iRep == -1)
		return false;

	if (fInfo >= 0)
	{
		const float iSkill = fSkill / MAX_BOT_SKILL;

		fInfo /= 800.0f;

		fInfo = std::min(fInfo, 1.0f);

		// more chance decresing rep if i have crap skill!!
		if (fInfo >= iSkill)
			return RANDOM_LONG(0, 100) >= iRep * 10;
	}
	else // more chance decreasing rep if it's already low
		return RANDOM_LONG(0, 100) >= iRep * 10;

	return false;
}

void CBot::EnemyDown(edict_t* pEnemy)
{
	//RemoveCondition(BOT_CONDITION_SEE_ENEMY);

	m_vRememberedPositions.removePosition(pEnemy);
}

void CBot::EnemyFound(edict_t* pEnemy)
// called when a new enemy is found
{
	UpdateCondition(BOT_CONDITION_SEE_ENEMY);

	m_fStrafeSpeed = 1;
	m_fStrafeTime = RANDOM_FLOAT(2.0f, 6.0f);

	m_pEnemy = pEnemy;

	if (pEnemy == nullptr)
		return;

	m_fFirstSeeEnemyTime = gpGlobals->time;

	/*if (gBotGlobals.IsMod(MOD_TFC))
	{
		if (m_pSpySpotted && pEnemy == m_pSpySpotted)
		{
			m_fSeeSpyTime = gpGlobals->time + RANDOM_FLOAT(5.0f, 10.0f);
		}
		// fighting a spy, not diguised?
		else if (pEnemy->v.playerclass == TFC_CLASS_SPY)
			SawSpy(pEnemy);
	}*/

	if (IsSquadLeader())
	{
		// back to normal
		m_stSquad->ChangeFormation(SQUAD_FORM_WEDGE);
		m_stSquad->SetCombatType(COMBAT_COMBAT);
	}

	RememberPosition(EntityOrigin(pEnemy), pEnemy, BOT_REMEMBER_1ST_SEE_ENEMY);

	m_fInvestigateSoundTime = gpGlobals->time + 2.0f;

	//if (std::strstr(STRING(pEnemy->v.classname), "osprey"))
	//	UpdateCondition(BOT_CONDITION_ENEMY_IS_OSPREY);
	//else
	//	RemoveCondition(BOT_CONDITION_ENEMY_IS_OSPREY);

	if (!gBotGlobals.m_BotCam.BotHasEnemy())
	{
		gBotGlobals.m_BotCam.SetCurrentBot(this);
	}

	/*if (gBotGlobals.IsMod(MOD_TFC))
	{
		if (!ThrowingGrenade() && !RANDOM_LONG(0, 4))
			ThrowGrenade(pEnemy);

		if (pEnemy->v.flags & FL_MONSTER)
		{
			if (FStrEq(STRING(pEnemy->v.classname), "building_sentrygun"))
				RememberPosition(pEnemy->v.origin, pEnemy, BOT_REMEMBER_SENTRY);
		}
	}*/

	if (m_fNextUseSayMessage > gpGlobals->time)
		return;

	m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(4.0f, 8.0f);

	// do something when an enemy is found
	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_BUMPERCARS:
		// beep the horn!
		Impulse(109);
		break;
	case MOD_NS:
		if (IsMarine() && EntityIsAlien(pEnemy))
			Impulse(SAYING_7);
		else if (IsAlien() && EntityIsMarine(pEnemy))
			Impulse(SAYING_4);
		break;
	case MOD_TS:
		// Honour the server's nopowerup setting, and ts_matchmode's tsm_bot_powerups
		// (BotPowerupsAllowed, CHANGE 10).
		//
		// Bots fired usepowerup unconditionally on sighting an enemy, so a server that
		// had turned powerups off still had its bots using them -- and nothing on the
		// server side can stop that, because a fake client sends no client commands for
		// a plugin to intercept.
		if (BotPowerupsAllowed())
			FakeClientCommand(m_pEdict, "usepowerup");

		// more chance of using special if good skilled
		if (m_pCurrentWeapon && m_pCurrentWeapon->GetID() != 36 && DistanceFrom(pEnemy->v.origin) > 200 && RANDOM_LONG(0, 100) < m_Profile.m_iSkill)
		{
			// this won't work anyway.. why was it put in ;P
			pev->button |= IN_ALT1;
		}

		break;
	}
}

bool CBot::HasSeenEnemy(const edict_t* pEnemy) const
// returns if we have seen this enemy
{
	return m_pLastEnemy == pEnemy;
}

void CBot::ReplyToMessage(char* szMessage, edict_t* pSender, const int iTeamOnly)
// make a reply using megaHAL from a message by another player
{
	char m_TempMessage[BOT_CHAT_MESSAGE_LENGTH];

	if (m_Tasks.HasTask(BOT_TASK_TYPE_MESSAGE))
	{
		return;
	}

	m_TempMessage[0] = 0;

	BotChatReply(this, szMessage, pSender, m_TempMessage);

	// got a reply?
	if (m_TempMessage[0])
	{
		std::strcpy(m_szChatString, m_TempMessage);
		AddPriorityTask(CBotTask(BOT_TASK_TYPE_MESSAGE, 0, pSender, iTeamOnly));
	}
}

CLearnedHeader::CLearnedHeader(const int iId)
{
	std::strncpy(this->szBotVersion, BOT_VER, 31);
	szBotVersion[31] = 0;

	iDataVersion = LEARNED_FILE_VER;
	iProfileId = iId;
}

bool CLearnedHeader::operator == (const CLearnedHeader& other) const
{
	return !std::strcmp(szBotVersion, other.szBotVersion) &&
		iProfileId == other.iProfileId &&
		iDataVersion == other.iDataVersion;
}

void CBot::loadLearnedData() const
{
	char tmp_filename[64];
	char filename[256];

	snprintf(tmp_filename, sizeof(tmp_filename), "%d.rld", m_Profile.m_iProfileId);

	UTIL_BuildFileName(filename, BOT_PROFILES_FOLDER, tmp_filename);

	// Use std::unique_ptr with a custom deleter for FILE*
	auto fileDeleter = [](std::FILE* file) {
		if (file) {
			std::fclose(file);
		}
	};

	const std::unique_ptr<std::FILE, decltype(fileDeleter)> bfp(std::fopen(filename, "rb"), fileDeleter);
	if (!bfp) {
		return; // File could not be opened
	}

	CLearnedHeader header = CLearnedHeader(m_Profile.m_iProfileId);
	const CLearnedHeader checkheader = CLearnedHeader(m_Profile.m_iProfileId);

	std::fread(&header, sizeof(CLearnedHeader), 1, bfp.get());

	if (checkheader != header) {
		BotMessage(nullptr, 0, "Bots learned data for %s (profile %d) header mismatch", tmp_filename, m_Profile.m_iProfileId);

		return;
	}

	if (std::feof(bfp.get())) {
		return;
	}

	// Load data
	if (m_GASurvival != nullptr)
		m_GASurvival->load(bfp.get(), 16);
	if (dec_attackElectrified != nullptr)
		dec_attackElectrified->load(bfp.get());
	if (dec_flapWings != nullptr)
		dec_flapWings->load(bfp.get());
	if (dec_runForCover != nullptr)
		dec_runForCover->load(bfp.get());
	if (dec_faceHurtOrigin != nullptr)
		dec_faceHurtOrigin->load(bfp.get());
	if (dec_jump != nullptr)
		dec_jump->load(bfp.get());
	if (dec_duck != nullptr)
		dec_duck->load(bfp.get());
	if (dec_strafe != nullptr)
		dec_strafe->load(bfp.get());
	if (m_pPersonalGAVals != nullptr)
		m_pPersonalGAVals->load(bfp.get(), 22);
	if (m_personalGA != nullptr)
		m_personalGA->load(bfp.get(), 22);
	if (m_pFlyGA != nullptr)
		m_pFlyGA->load(bfp.get(), 6);
	if (m_pFlyGAVals != nullptr)
		m_pFlyGAVals->load(bfp.get(), 6);
	if (dec_followEnemy != nullptr)
		dec_followEnemy->load(bfp.get());
	if (m_pTSWeaponSelect != nullptr)
		m_pTSWeaponSelect->load(bfp.get(), 8 /*+MAX_WEAPONS*/);
	if (dec_stunt != nullptr)
		dec_stunt->load(bfp.get());
	if (m_pCombatBits != nullptr)
		m_pCombatBits->load(bfp.get(), 1);
	// No need to explicitly call std::fclose; std::unique_ptr will handle it
}

void CBot::saveLearnedData() const
{
	char tmp_filename[64];
	char filename[256];

	snprintf(tmp_filename, sizeof(tmp_filename), "%d.rld", m_Profile.m_iProfileId);

	UTIL_BuildFileName(filename, BOT_PROFILES_FOLDER, tmp_filename);

	// Use std::unique_ptr with a custom deleter for FILE*
	auto fileDeleter = [](std::FILE* file) {
		if (file) {
			std::fclose(file);
		}

	};

	const std::unique_ptr<std::FILE, decltype(fileDeleter)> bfp(std::fopen(filename, "wb"), fileDeleter);
	if (!bfp) {
		return; // File could not be opened
	}

	const CLearnedHeader header = CLearnedHeader(m_Profile.m_iProfileId);

	std::fwrite(&header, sizeof(CLearnedHeader), 1, bfp.get());

	// MUST BE IN SAME ORDER AS LOADING!
	if (m_GASurvival != nullptr)
		m_GASurvival->save(bfp.get());
	if (dec_attackElectrified != nullptr)
		dec_attackElectrified->save(bfp.get());
	if (dec_flapWings != nullptr)
		dec_flapWings->save(bfp.get());
	if (dec_runForCover != nullptr)
		dec_runForCover->save(bfp.get());
	if (dec_faceHurtOrigin != nullptr)
		dec_faceHurtOrigin->save(bfp.get());
	if (dec_jump != nullptr)
		dec_jump->save(bfp.get());
	if (dec_duck != nullptr)
		dec_duck->save(bfp.get());
	if (dec_strafe != nullptr)
		dec_strafe->save(bfp.get());
	if (m_pPersonalGAVals != nullptr)
		m_pPersonalGAVals->save(bfp.get());
	if (m_personalGA != nullptr)
		m_personalGA->save(bfp.get());
	if (m_pFlyGA != nullptr)
		m_pFlyGA->save(bfp.get());
	if (m_pFlyGAVals != nullptr)
		m_pFlyGAVals->save(bfp.get());
	if (dec_followEnemy != nullptr)
		dec_followEnemy->save(bfp.get());
	if (m_pTSWeaponSelect != nullptr)
		m_pTSWeaponSelect->save(bfp.get());
	if (dec_stunt != nullptr)
		dec_stunt->save(bfp.get());
	if (m_pCombatBits != nullptr)
		m_pCombatBits->save(bfp.get());
	//	if ( dec_firepercent != NULL )
	//		dec_firepercent->save(bfp.get());
	// No need to explicitly call std::fclose; std::unique_ptr will handle it
}

void CBot::FreeLocalMemory()
{
	// Free all stacks/queues...
	/*
	if ( m_pAimingGA != NULL )
	{
		m_pAimingGA->freeGlobalMemory();
		delete m_pAimingGA;
		m_pAimingGA;
	}
	if ( m_pAimingGAVals != NULL )
	{
		delete m_pAimingGAVals;
		m_pAimingGAVals = NULL;
	}

	if ( m_pAiming != NULL )
	{
		delete m_pAiming;
		m_pAiming = NULL;
	}
	//*/

	if (m_GASurvival != nullptr)
	{
		m_GASurvival->freeMemory();
		delete m_GASurvival;
		m_GASurvival = nullptr;
	}

	if (m_pCombatBits)
	{
		delete m_pCombatBits;
		m_pCombatBits = nullptr;
	}

	if (m_pVisibles != nullptr)
	{
		m_pVisibles->freeMemory();
		delete m_pVisibles;
		m_pVisibles = nullptr;
	}

	if (dec_attackElectrified != nullptr)
	{
		delete dec_attackElectrified;
		dec_attackElectrified = nullptr;
	}
	if (dec_flapWings != nullptr)
	{
		delete dec_flapWings;
		dec_flapWings = nullptr;
	}
	if (dec_runForCover != nullptr)
	{
		delete dec_runForCover;
		dec_runForCover = nullptr;
	}
	if (dec_faceHurtOrigin != nullptr)
	{
		delete dec_faceHurtOrigin;
		dec_faceHurtOrigin = nullptr;
	}
	if (dec_jump != nullptr)
	{
		delete dec_jump;
		dec_jump = nullptr;
	}
	if (dec_duck != nullptr)
	{
		delete dec_duck;
		dec_duck = nullptr;
	}
	if (dec_strafe != nullptr)
	{
		delete dec_strafe;
		dec_strafe = nullptr;
	}

	if (m_pPersonalGAVals != nullptr)
	{
		delete m_pPersonalGAVals;
		m_pPersonalGAVals = nullptr;
	}

	if (m_personalGA != nullptr)
	{
		m_personalGA->freeGlobalMemory();
		delete m_personalGA;
		m_personalGA = nullptr;
	}

	if (m_pFlyGA != nullptr)
	{
		m_pFlyGA->freeGlobalMemory();
		delete m_pFlyGA;
		m_pFlyGA = nullptr;
	}

	if (m_pFlyGAVals != nullptr)
	{
		delete m_pFlyGAVals;
		m_pFlyGAVals = nullptr;
	}

	if (dec_followEnemy != nullptr)
	{
		delete dec_followEnemy;
		dec_followEnemy = nullptr;
	}

	if (m_pTSWeaponSelect != nullptr)
	{
		delete m_pTSWeaponSelect;
		m_pTSWeaponSelect = nullptr;
	}

	if (dec_stunt != nullptr)
	{
		delete dec_stunt;
		dec_stunt = nullptr;
	}

	/*if ( dec_firepercent != NULL )
	{
		delete dec_firepercent;
		dec_firepercent = NULL;
	}*/

	m_stBotPaths.Destroy();
	//m_stBotVisibles.Destroy();
	m_stFailedPaths.ClearFailedPaths();

	m_Tasks.FlushTasks();

	m_Profile.m_Rep.Destroy();

	sOpenList.Clear();
	//sOpenList.Destroy();

	m_FailedGoals.Destroy();

	if (m_Profile.m_HAL)
	{
		FreeHALBrain(&m_Profile);

		//		if (m_Profile.m_HAL != NULL)
		std::free(m_Profile.m_HAL);

		m_Profile.m_HAL = nullptr;
	}
}

bool CBot::WantToLeaveGame() const
{
	/*

			Cheeseh's leave the game formula!

			  leave game prob = (255-Boredom)*(m_fJoinGameTime)

		*/
	const float fTimelimit = CVAR_GET_FLOAT("mp_timelimit");
	const float fBoredompercent = static_cast<float>(255 - static_cast<int>(m_iBoredom)) / 255;
	const float fLongGameTime = 1.0f - (fTimelimit * 60.0f - (gpGlobals->time - m_fJoinServerTime)) / (fTimelimit * 60.0f);

	//long game time = 0 to 1 number, 0 meaning 0% of time spent on server,
	//1 means 100% of time spent on server
	return fBoredompercent * fLongGameTime > RANDOM_FLOAT(0.75f, 1.0f); // 75% or more of wanting to leave
}

void CBot::Init()
// Initialise everything required.
{
	std::memset(this, 0, sizeof(CBot));
	//*this = CBot();

	m_iBoredom = 127;

	m_bCommInit = true;

	//m_MegaHALTalkEdict = NULL;

	//m_bSelectedCar = false;

	//m_Profile.m_HAL = NULL;

	//m_iNextWaypoint = -1;

	//	m_GoalTasks.Destroy();

	//m_WptObjectiveTask = CBotTask(BOT_TASK_NONE);
	sOpenList.Clear();

	//sOpenList.Init();

	m_fCombatFitness = 0.0f;
	m_fTurnSpeed = gBotGlobals.m_fTurnSpeed;//BOT_DEFAULT_TURN_SPEED;
	m_fMaxSpeed = 290.0f;

	m_iWaypointGoalIndex = -1;
	m_iCurrentWaypointIndex = -1;

	m_fPrevWaypointDist = H9_WorldSpan(); // H9 (CHANGE 26): 4096 on GoldSrc, the map's width on Xash

	m_szBotName = nullptr;

	m_Profile.m_Rep.Init();

	m_Profile.m_iNumGames = 0;
	m_Profile.m_iFavMod = 1;   // any mod
	m_Profile.m_iFavTeam = 5;  // any team
	m_Profile.m_szFavMap = nullptr; // no map
	m_Profile.m_iSkill = DEF_BOT_SKILL; // mid skill
	m_Profile.m_szSpray = nullptr; // no spray
	m_Profile.m_szBotName = BOT_DEFAULT_NAME; // rcbot default name (PREFERRED NAME)

	m_Profile.m_iProfileId = 0;

	////////////////////////////////
	// NS STUFF

	m_Profile.m_GorgePercent = 50;
	m_Profile.m_LerkPercent = 50;
	m_Profile.m_FadePercent = 50;
	m_Profile.m_OnosPercent = 50;

	m_iTeam = TEAM_AUTOTEAM;

	m_fReactionTime = BOT_DEFAULT_REACTION_TIME;
	m_fThinkTime = BOT_DEFAULT_THINK_TIME;

	m_bIsUsed = false;

	m_iRespawnState = RESPAWN_NEED_TO_RESPAWN;

	m_CurrentTask = nullptr;

	m_bHasOrder = false;

	m_fSecDelTime = BOT_DEF_MSECDELTIME;

	m_FailedGoals.Destroy();
	//m_iLastFailedGoalWaypoint = -1;

	m_pVisibles = nullptr;
	dec_flapWings = nullptr;
	m_GASurvival = nullptr;

	m_pCombatBits = nullptr;
	dec_runForCover = nullptr;
	dec_faceHurtOrigin = nullptr;
	dec_followEnemy = nullptr;
	dec_attackElectrified = nullptr;
	dec_jump = nullptr;
	dec_duck = nullptr;
	dec_stunt = nullptr;
	dec_strafe = nullptr;
	m_pPersonalGAVals = nullptr;
	m_personalGA = nullptr;
	m_pFlyGAVals = nullptr;
	m_pFlyGA = nullptr;
	m_pTSWeaponSelect = nullptr;

	SpawnInit(true);
}

void CBot::setupDataStructures()
{
	/*
	if ( m_pAimingGA == NULL )
		m_pAimingGA = new CGA(10);
	if ( m_pAiming == NULL )
		m_pAiming = new NN(3,3,3,2);
	if ( m_pAimingGAVals == NULL )
	{
		vector <ga_value> weights;
		m_pAimingGAVals = new CBotGAValues();
		m_pAiming->getWeights(&weights);
		m_pAimingGAVals->setVector(weights);
	}
	//*/

	if (m_pVisibles == nullptr)
		m_pVisibles = new CBotVisibles();

	if (dec_flapWings == nullptr)
	{
		dec_flapWings = new CPerceptron(4);
		//	dec_flapWings->load("fwp",m_Profile.m_iProfileId);
	}
	// energy & +ve/-ve height & onground & zvelocity

	if (m_GASurvival == nullptr)
	{
		m_GASurvival = new CBotGAValues();
		//	m_GASurvival->loadForBot("gas",m_Profile.m_iProfileId);
	}

	if (!m_pCombatBits)
	{
		m_pCombatBits = new CIntGAValues(0);
	}

	//if ( dec_firepercent == NULL )
//		dec_firepercent = new CPerceptron(MAX_WEAPONS);

	if (dec_runForCover == nullptr)
	{
		dec_runForCover = new CPerceptron(3);
		//	dec_runForCover->load("rfcp",m_Profile.m_iProfileId);
	}

	if (dec_faceHurtOrigin == nullptr)
	{
		dec_faceHurtOrigin = new CPerceptron(3);
		//	dec_faceHurtOrigin->load("fhop",m_Profile.m_iProfileId);
	}

	if (dec_followEnemy == nullptr)
	{
		dec_followEnemy = new CPerceptron(3);
		//	dec_followEnemy->load("fep",m_Profile.m_iProfileId);
	}

	if (dec_attackElectrified == nullptr)
	{
		dec_attackElectrified = new CPerceptron(7);
		//	dec_attackElectrified->load("aep",m_Profile.m_iProfileId);
	}

	if (dec_jump == nullptr)
	{
		dec_jump = new CPerceptron(4);
		//	dec_jump->load("jp",m_Profile.m_iProfileId);
	}

	if (dec_duck == nullptr)
	{
		dec_duck = new CPerceptron(4);
		//dec_duck->load("dp",m_Profile.m_iProfileId);
	}

	if (dec_stunt == nullptr)
	{
		dec_stunt = new CPerceptron(5);
	}

	if (dec_strafe == nullptr)
	{
		dec_strafe = new CPerceptron(4);
		//dec_strafe->load("strp",m_Profile.m_iProfileId);
	}

	if (m_pPersonalGAVals == nullptr)
	{
		m_pPersonalGAVals = new CBotGAValues();
		//m_pPersonalGAVals->loadForBot("pga",m_Profile.m_iProfileId);
	}
	//if ( dec_feign == NULL )
	//	dec_feign = new CPerceptron(3);
	if (m_personalGA == nullptr)
	{
		m_personalGA = new CGA(5);
		//m_personalGA->loadBotGA("perga",m_Profile.m_iProfileId);
	}

	if (m_pFlyGAVals == nullptr)
	{
		m_pFlyGAVals = new CBotGAValues();
	}

	m_pFlyGAVals->clear();
	// custom : lerk hold & flap time
	m_pFlyGAVals->add(RANDOM_FLOAT(0.0f, 0.2f)); // 0
	m_pFlyGAVals->add(RANDOM_FLOAT(0.0f, 0.2f)); // 1

	m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 2
	m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 3
	m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 4
	m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 5

	//m_pFlyGAVals->loadForBot("fgaval",m_Profile.m_iProfileId);

	if (m_pFlyGA == nullptr)
	{
		m_pFlyGA = new CGA(6);
		//m_pFlyGA->loadBotGA("flyga",m_Profile.m_iProfileId);
	}

	if (m_pTSWeaponSelect == nullptr)
	{
		m_pTSWeaponSelect = new CBotGAValues();
	}

	m_pTSWeaponSelect->clear();
	m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1)); //0
	m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1));
	m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1));

	m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1)); // 3
	m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1));
	m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1));
	m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1));
	m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1));

	//for ( int i = 0; i < MAX_WEAPONS; i ++ )
		//	m_pTSWeaponSelect->add(RANDOM_FLOAT(0,1)); //7+37 = 44 (45)// fire percent

	/*	if ( m_pAiming == NULL )
	{
		m_pAiming = new NNGATrained (3, 6, 3, 3 );

		vector<CNNTrainSet>
	}*/

	loadLearnedData();
}

void CBot::SpawnInit(const bool bInit)
{
	m_fLastPlaceDetpack = 0.0f;
	m_fNextShootButton = 0.0f;
	m_bNearestRememberPointVisible = false;
	m_bZoom = false;
	//m_bSelectedGun = 0;
	RemoveCondition(BOT_CONDITION_SELECTED_GUN);
	m_fPrevFlyHeight = 0.0f;
	m_pTank = nullptr;
	m_pElectricEnemy = nullptr;
	m_bUsedMelee = false;

	m_bPlacedPipes = false;
	//m_pSpySpotted = NULL;
	//m_bIsDisguised = false;
	m_fGrenadePrimeTime = 0.0f;
	m_iGrenadeHolding = 0;

	m_bAcceptHealth = false;

	m_fNextUseScientist = 0.0f;
	m_fNextUseBarney = 0.0f;

	m_fNextGetEnemyTime = 0.0f;

	m_vAvoidMoveTo = Vector(0, 0, 0);
	m_fAvoidTime = 0.0f;

	m_fUpgradeTime = 0.0f;

	m_fHoldAttackTime = 0.0f;
	m_iGear = 0;
	m_bNotFollowingWaypoint = false;
	m_fLastNoMove = 0.0f;
	m_iVisUpdateRevs = 0;
	m_fUpTime = 0.0f;
	m_fAttemptEvolveTime = 0.0f;
	m_fLookForBuildableTime = 0.0f;
	//	m_iLastCurrentWaypoint = -1;
	m_fNextBuildTime = 0.0f;
	m_fNextUseVGUI = 0.0f;
	m_bSaidInPosition = false;
	m_bSaidMoveOut = false;
	m_fNextClearFailedGoals = 0.0f;

	// bInit is true upon constructors (DONT DESTROY ANYTHING!)
	if (!bInit)
	{
		m_bHasAskedForOrder = false;
		m_fRespawnTime = 0;
		CBotTask TypeMessageTask;

		if (!m_Tasks.NoTasksLeft())
			m_Tasks.GetTask(BOT_TASK_TYPE_MESSAGE, &TypeMessageTask);

		m_Tasks.FlushTasks();

		if (!HasCondition(BOT_CONDITION_DONT_CLEAR_OBJECTIVES))
		{
			m_TSObjectives.Clear();
			/*
			while ( !m_TSObjectives.empty() )
			{
				//	delete m_TSObjectives.top();
				m_TSObjectives.pop();
			}*/
		}

		clearUsedTeleporters();

		m_fChatMessageTime = gpGlobals->time + RANDOM_FLOAT(10, 20);//Use RANDOM_FLOAT instead? [APG]RoboCop[CL]

		if (gBotGlobals.IsMod(MOD_BG))
		{
			// possible max speed fix.
			if (pev && pev->maxspeed > m_fMaxSpeed)
				m_fMaxSpeed = pev->maxspeed;
		}
		/*else if (gBotGlobals.IsMod(MOD_SI))
		{	// get longjump
			if (g_Researched[UTIL_GetTeam(m_pEdict)][RESEARCH_LEGS_2].researched ||
				g_Researched[UTIL_GetTeam(m_pEdict)][RESEARCH_LEGS_2].stolen)
				m_bHasLongJump = true;

			// get our max armor
			if ((g_Researched[UTIL_PlayersOnTeam(iTeam)][RESEARCH_ARMOR_100].researched ||
				g_Researched[pBot->team][RESEARCH_ARMOR_100].stolen) &&
				!g_Researched[pBot->team][RESEARCH_ARMOR_100].disabled &&
				pBot->armorvalue < 100.0f)
				pBot->armorvalue = 100.0f;
			else if ((g_Researched[pBot->team][RESEARCH_ARMOR_75].researched ||
				g_Researched[pBot->team][RESEARCH_ARMOR_75].stolen) &&
				!g_Researched[pBot->team][RESEARCH_ARMOR_75].disabled &&
				pBot->armorvalue < 75.0f)
				pBot->armorvalue = 75.0f;
			else if ((g_Researched[pBot->team][RESEARCH_ARMOR_50].researched ||
				g_Researched[pBot->team][RESEARCH_ARMOR_50].stolen) &&
				!g_Researched[pBot->team][RESEARCH_ARMOR_50].disabled &&
				pBot->armorvalue < 50.0f)
				pBot->armorvalue = 50.0f;
			else if ((g_Researched[pBot->team][RESEARCH_ARMOR_25].researched ||
				g_Researched[pBot->team][RESEARCH_ARMOR_25].stolen) &&
				!g_Researched[pBot->team][RESEARCH_ARMOR_25].disabled &&
				pBot->armorvalue < 25.0f)
				pBot->armorvalue = 25.0f;

			// get our max health
			if ((g_Researched[pBot->team][RESEARCH_STRENGTH2].researched ||
				g_Researched[pBot->team][RESEARCH_STRENGTH2].stolen) &&
				!g_Researched[pBot->team][RESEARCH_STRENGTH2].disabled &&
				pBot->max_health < 150.0f)
				pBot->max_health = 150.0f;
			else if ((g_Researched[pBot->team][RESEARCH_STRENGTH].researched ||
				g_Researched[pBot->team][RESEARCH_STRENGTH].stolen) &&
				!g_Researched[pBot->team][RESEARCH_STRENGTH].disabled &&
				pBot->max_health < 125.0f)
				pBot->max_health = 125.0f;
		}
		*/
		else if (gBotGlobals.IsNS()) // quicker check
		{
			if (m_OrderTask.Task() != BOT_TASK_NONE)
			{
				AddPriorityTask(m_OrderTask);
			}
		}

		if (TypeMessageTask.Task() != BOT_TASK_NONE)
			AddPriorityTask(TypeMessageTask);

		//		m_iNextWaypoint = -1;
		m_stBotPaths.Destroy();     // the bot will be at a different
		// position most likely after spawning so clear its paths
		//m_stBotVisibles.Destroy();  // free the list of visible entities
		//	m_stBotVisibles.Destroy();

		sOpenList.Clear();
		//sOpenList.Destroy();

		int team = GetTeam();

		if (team < 0 || team >= MAX_TEAMS)
			team = 0;

		if (m_personalGA->canPick())
		{
			IIndividual* ind = m_personalGA->pick();

			m_pPersonalGAVals->freeMemory();
			delete m_pPersonalGAVals;

			m_pPersonalGAVals = static_cast<CBotGAValues*>(ind);
			m_pPersonalGAVals->setFitness(0);
		}
		else
		{
			m_pPersonalGAVals->clear();
			// weights

			// jump
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 0
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 1
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 2
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 3
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 4

			// duck
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 5
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 6
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 7
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 8
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 9

			// strafe
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 10
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 11
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 12
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 13
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 14

			// electric enemy
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 15
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 16
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 17
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 18
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 19
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 20
			m_pPersonalGAVals->add(RANDOM_FLOAT(-1, 1)); // 21
		}

		dec_attackElectrified->setWeights(m_pPersonalGAVals, 15, 7);

		if (gBotGlobals.m_enemyCostGAsForTeam[team].canPick())
		{
			IIndividual* costs = gBotGlobals.m_enemyCostGAsForTeam[team].pick();

			m_GASurvival->freeMemory();
			delete m_GASurvival;

			m_GASurvival = static_cast<CBotGAValues*>(costs);
			m_GASurvival->setFitness(0);
		}
		else
		{
			m_GASurvival->clear();
			// friendly cost
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 0
			// enemy cost
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 1
			// inanimate cost
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 2
			// grenade cost
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 3

			// run cover bias weight
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 4
			// health lost
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 5
			// health now
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 6
			// distance weight
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 7

			// face hurt origin bias weight
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 8
			// health lost
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 9
			// health now
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 10
			// distance weight
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 11

			// follow enemy bias weight
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 12
			// follow enemy distance
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 13
			// health now weight
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 14
			// enemy size
			m_GASurvival->add(RANDOM_FLOAT(-1, 1)); // 15

			///// custom
			// tfc-bias
		/*m_GASurvival->add(RANDOM_FLOAT(-1,1)); // 16
			// tfc-health
			m_GASurvival->add(RANDOM_FLOAT(-1,1)); // 17
			// tfc-disguised
			m_GASurvival->add(RANDOM_FLOAT(-1,1)); // 18
			m_GASurvival->add(RANDOM_FLOAT(-1,1));*/
		}
	}

	m_iBotWeapons = 0;
	m_pCurrentWeapon = nullptr;

	m_fNextCheckCover = 0.0f;

	m_pLastEnemy = nullptr;

	m_bHasLongJump = false;

	//m_pNearestAmmoDisp = NULL;

	m_iLastFailedWaypoint = -1;

	//m_fMaxDangerFactor = 0.0f;
	//m_fMinDangerFactor = 0.0f;

	m_fListenToSoundTime = 0.0f;

	//m_bGotEnemyPath = false;

	m_fLastCallRunPlayerMove = 0.0f;

	m_pPickupEntity = nullptr;

	m_fLastUpdateConditions = 0.0f;

	m_CurrentTask = nullptr;

	m_fLastThinkTime = 0.0f;
	m_fUpdateWaypointTime = 0.0f;

	//    m_pSound = NULL;
	m_bKill = false;
	//    m_bShotFailed = false;
	m_bCanUseAmmoDispenser = true;

	//  m_bCurrentLookDirIsValid = false;
	m_fLastLookTime = 0.0f;

	m_bMoveToIsValid = false;       // Is false When bot has no waypoint.

	/////////////////////////////
	// NAVIGATION RELATED

	m_iWaypointGoalIndex = -1;
	//	m_iPrevWaypointGoalIndex = -1;
	m_iCurrentWaypointIndex = -1;
	m_iPrevWaypointIndex = -1;
	m_iCurrentWaypointFlags = 0;
	m_fPrevWaypointDist = H9_WorldSpan(); // H9 (CHANGE 26): 4096 on GoldSrc, the map's width on Xash
	m_fLastSeeWaypoint = 0.0f;

	m_fStuckTime = 0.0f;
	m_fMoveSpeed = 0.0f;
	m_fUpSpeed = 0.0f;
	m_fStrafeSpeed = 0.0f;

	m_fStrafeTime = 0.0f;

	m_fStartJumpTime = 0.0f;
	m_fEndJumpTime = 0.0f;
	m_fStartDuckTime = 0.0f;
	m_fEndDuckTime = 0.0f;

	m_fWallAtLeftTime = 0.0f;
	m_fWallAtRightTime = 0.0f;

	m_fUpdateVisiblesTime = 0.0f;
	m_fMonsterHealth = 0.0f;
	m_pSoldierHurt = nullptr; // a soldier's blow is answered in the life it hit (CHANGE 23)
	m_iSoldierHurtSerial = 0;
	m_fSoldierHurtTime = 0.0f;

	// A roaming citizen's attacker is its attacker for this life only, and its count of where it
	// has got to starts again with the next one (RoamThink, CHANGE 8).
	m_bRoamStarted = false;
	m_vRoamLastOrigin = Vector(0, 0, 0);
	m_vRoamProgressFrom = Vector(0, 0, 0);
	m_fRoamProgressTime = 0.0f;
	m_fRoamNextRegoal = 0.0f;
	m_fRoamNextUnstick = 0.0f;
	m_fRoamHealth = 0.0f;
	m_pRoamAttacker = nullptr;
	m_iRoamAttackerId = 0;
	m_fRoamHurtTime = 0.0f;
	m_fRoamNextFists = 0.0f;
	m_pRoamSeeks = nullptr;
	m_vRoamSeekFrom = Vector(0, 0, 0);

	// The Mech's weapons are announced again with the next life's ResetHUD (CHANGE 13).
	m_Mech.reset();
	m_Frag = frag::State();
	m_Cover = cover::State();
	m_Fight = fight::State();

	// Nothing of the objective post it had in its last life (CHANGE 11).
	if (!bInit && m_pEdict != nullptr)
		ObjForgetBot(ENTINDEX(m_pEdict));

	////////////////////////////
	// NATURAL SELECTION RELATED

	// Bot died, lost upgrades
	//	m_siLastGestationState = 0;
	//	m_siCurrentUpgrades = 0;

	///////////////////////////
	// TASK RELATED

	// Keep unfinished tasks untouched for now

	////////////////////////////
	// ENEMY RELATED

	m_pEnemy = nullptr;

	m_fFirstSeeEnemyTime = 0.0f;
	m_fGetAimVectorTime = 0.0f;

	m_pEnemyRep = nullptr;

	////////////////////////////
	// Science and Industry

	////////////////////////////
	// MISCELLANEOUS

	//	m_siLadderDir = LADDER_UNKNOWN;

	if (HasCondition(BOT_CONDITION_DONT_CLEAR_OBJECTIVES))
		m_ibBotConditions = BOT_CONDITION_DONT_CLEAR_OBJECTIVES;
	else
		m_ibBotConditions = 0;

	//m_Tasks.FlushTasks();
	m_fFindPathTime = 0.0f;

	m_pAvoidEntity = nullptr;

	m_bNeedToInit = false;

	//Vector m_vCurrentLookDir = Vector(0, 0, 0);
	//    m_bCurrentLookDirIsValid = false;

	m_vMoveToVector = Vector(0, 0, 0);

	m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
	m_fLastLookTime = 0.0f;

	m_fGetAimVectorTime = 0.0f;

	m_fNextUseSayMessage = 0.0f;

	m_fIdealMoveSpeed = m_fMaxSpeed;
}

int CBot::GetTeam() const
{
	return UTIL_GetTeam(m_pEdict);
}

/*bool CBot::EvolveInto(const int iSpecies) const
{
	return UTIL_EvolveInto(m_pEdict, iSpecies);
}*/

int CBot::SpeciesOnTeam(const int iSpecies) const
{
	return UTIL_SpeciesOnTeam(iSpecies, GetTeam());
}

/*int CBot::EvolvedSpeciesOnTeam(const int iSpecies) const
{
	return UTIL_EvolvedSpeciesOnTeam(iSpecies, GetTeam(), true);
}*/

void CBot::BotChat(eBotChatType iChatType, edict_t* pChatEdict, const bool bSayNow)
// pChatEdict will be NULL if not directly talking to someone
{
	const CClient* pClient = nullptr;
	int iTeamOnly = 0;

	if (!FBitSet(gBotGlobals.m_iConfigSettings, BOT_CONFIG_CHATTING))
		return;

	if (m_Tasks.HasTask(BOT_TASK_TYPE_MESSAGE))
		return; // already trying to talk to someone...

	dataUnconstArray <char*>* pChatArray = nullptr;

	int iArrayNum = -1;

	if (pChatEdict)
	{
		if (pChatEdict->v.flags & FL_CLIENT)
		{
			pClient = gBotGlobals.m_Clients.GetClientByEdict(pChatEdict);
		}

		if (pClient == nullptr)
		{
			BugMessage(nullptr, "Caution : BotChat() Can't find pClient to talk to (Probably a bot fell/drowned/died from worldspawn)");
		}

		// lots of repetitive coding here, but I'd like bots to chat as much as possible ;)
		// i.e. even if its not chatting to a client as long as the message it wants to say
		// is kind of generic.

		if (pClient == nullptr)
			iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.AverageRepOnServer());
		else if (pChatEdict->v.flags & FL_CLIENT)
		{
			iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.GetClientRep(pClient));
		}
	}

	switch (iChatType)
	{
	case BOT_CHAT_LEAVEGAME:
	{
		pChatArray = &gBotGlobals.m_BotChat.m_LeaveGame[iArrayNum];
	}
	break;
	case BOT_CHAT_KILLS:
		//if ( pClient == NULL )
		//	pChatArray = &gBotGlobals.m_BotChat.m_Kills[1];
		//else if ( pChatEdict->v.flags & FL_CLIENT )
	{
		//	iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.GetClientRep(pClient));
		pChatArray = &gBotGlobals.m_BotChat.m_Kills[iArrayNum];
	}
	break;
	case BOT_CHAT_KILLED:
		//if ( pClient == NULL )
		//	pChatArray = &gBotGlobals.m_BotChat.m_Killed[1];
		//else if ( pChatEdict->v.flags & FL_CLIENT )
	{
		//	iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.GetClientRep(pClient));
		pChatArray = &gBotGlobals.m_BotChat.m_Killed[iArrayNum];
	}
	break;
	case BOT_CHAT_IDLE:
		pChatArray = &gBotGlobals.m_BotChat.m_Idle;
		break;
	case BOT_CHAT_THANKS:
		//if ( pClient == NULL )
		//	pChatArray = &gBotGlobals.m_BotChat.m_Thanks[1];
		//else if ( pChatEdict->v.flags & FL_CLIENT )
	{
		//	iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.GetClientRep(pClient));
		pChatArray = &gBotGlobals.m_BotChat.m_Thanks[iArrayNum];
	}
	break;
	case BOT_CHAT_GREETINGS:
		//if ( pClient == NULL )
		//	pChatArray = &gBotGlobals.m_BotChat.m_Greetings[1];
		//else if ( pChatEdict->v.flags & FL_CLIENT )

	{
		const int iIndex = ENTINDEX(pChatEdict) - 1;

		if (iIndex < 0 || iIndex >= MAX_PLAYERS)
			return;

		if (!m_SaidGreetingsTo.test(iIndex))
		{
			m_SaidGreetingsTo.set(iIndex);

			iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.GetClientRep(pClient));
			pChatArray = &gBotGlobals.m_BotChat.m_Greetings[iArrayNum];
		}
		else
			return; // Already greeted this player!
	}
	break;
	case BOT_CHAT_LAUGH:
		//if ( pClient == NULL )
		//	pChatArray = &gBotGlobals.m_BotChat.m_Laugh[1];
		//else if ( pChatEdict->v.flags & FL_CLIENT )
	{
		//	iArrayNum = BotFunc_GetRepArrayNum(m_Profile.m_Rep.GetClientRep(pClient));
		pChatArray = &gBotGlobals.m_BotChat.m_Laugh[iArrayNum];
	}
	break;
	case BOT_CHAT_MAX:
		break;
	case BOT_CHAT_HELP:
		iTeamOnly = 1;
		pChatArray = &gBotGlobals.m_BotChat.m_Help;
		break;
	case BOT_CHAT_UNKNOWN:
		break;
	//default:
	//	return;
	}

	if (pChatArray == nullptr)
		return;

	if (pChatArray->IsEmpty())
		return;

	// ahhh!
	assert(pChatArray->Size() > 0);

	const char* pChatStr = pChatArray->Random();

	if (pChatStr == nullptr)
		return;

	std::strncpy(m_szChatString, pChatStr, BOT_CHAT_MESSAGE_LENGTH - 1);
	m_szChatString[BOT_CHAT_MESSAGE_LENGTH - 1] = 0;

	// fill in talking player
	if (std::strstr(m_szChatString, "%n"))
	{
		if (pChatEdict == nullptr)
			return;
		if (!(pChatEdict->v.flags & FL_CLIENT))
			return;
		char szName[80];

		RemoveNameTags(STRING(pChatEdict->v.netname), szName);

		if (!BotFunc_FillString(m_szChatString, "%n", szName, BOT_CHAT_MESSAGE_LENGTH))
			return;
	}

	// fill in a random player name
	if (std::strstr(m_szChatString, "%r"))
	{
		const char* szPlayerName;

		if ((szPlayerName = BotFunc_GetRandomPlayerName(this, 0)) == nullptr)
		{
			return;
		}

		char szName[80];

		RemoveNameTags(szPlayerName, szName);

		if (!BotFunc_FillString(m_szChatString, "%r", szName, BOT_CHAT_MESSAGE_LENGTH))
			return;
	}

	// fill in a player name I like
	if (std::strstr(m_szChatString, "%g"))
	{
		const char* szPlayerName;

		if ((szPlayerName = BotFunc_GetRandomPlayerName(this, 1)) == nullptr)
		{
			return;
		}

		char szName[80];

		RemoveNameTags(szPlayerName, szName);

		if (!BotFunc_FillString(m_szChatString, "%g", szName, BOT_CHAT_MESSAGE_LENGTH))
			return;
	}

	// fill in a player name I don't like
	if (std::strstr(m_szChatString, "%b"))
	{
		const char* szPlayerName;

		if ((szPlayerName = BotFunc_GetRandomPlayerName(this, -1)) == nullptr)
		{
			return;
		}

		char szName[80];

		RemoveNameTags(szPlayerName, szName);

		if (!BotFunc_FillString(m_szChatString, "%b", szName, BOT_CHAT_MESSAGE_LENGTH))
			return;
	}

	// fill in a random enemy's name
	if (std::strstr(m_szChatString, "%e"))
	{
		const char* szPlayerName;

		if ((szPlayerName = BotFunc_GetRandomPlayerName(this, 2)) == nullptr)
		{
			return;
		}

		char szName[80];

		RemoveNameTags(szPlayerName, szName);

		if (!BotFunc_FillString(m_szChatString, "%e", szName, BOT_CHAT_MESSAGE_LENGTH))
			return;
	}

	// fill in the map name
	if (!BotFunc_FillString(m_szChatString, "%m", STRING(gpGlobals->mapname), BOT_CHAT_MESSAGE_LENGTH))
		return;

	if (m_szChatString[0])
	{
		// shouldn't happen anyway after adding max len to FillString
		/*if ( std::strlen(m_szChatString) > (BOT_CHAT_MESSAGE_LENGTH-1) )
		{
			m_szChatString[BOT_CHAT_MESSAGE_LENGTH-1] = 0;

			BotMessage(NULL,1,"\nERROR: Memory Overflow upon filling bot chat message \"%s\"\n[%s] Chat line may be too long on some circumstances",m_szChatString,BOT_TAG);
			BotMessage(NULL,1,"\nGame has ceased, look for the message in the %s file and decrease the length of that line",BOT_CHAT_FILE);
			return;
		}*/
		if (bSayNow)
			AddPriorityTask(CBotTask(BOT_TASK_TYPE_MESSAGE, 0, nullptr, iTeamOnly));
		else
			AddTask(CBotTask(BOT_TASK_TYPE_MESSAGE, 0, nullptr, iTeamOnly));
	}
}

bool CBot::BotCanUseBuiltStructure(const edict_t* structure) const // TODO: Experimental [APG]RoboCop[CL]
{
	if (!structure || FNullEnt(structure))
		return false;

	if (structure->v.owner != m_pEdict)
		return false;

	if (structure->v.health <= 0.0f)
		return false;

	return true;
}

const char* BotFunc_GetRandomPlayerName(CBot* pBot, const int iState)
// Get a random playername, depending on iState...
	// iState 0 will return any random player name
	// iState -1 will return a random bad rep player name
	// iState 1 will return a random good rep player name
	// iState 2 will return a random ENEMY player name
{
	dataUnconstArray<const char*> arrayNames;

	const edict_t* pEdict = pBot->m_pEdict;

	CClient* pClient;

	int iGotRep;

	arrayNames.Init();

	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t* pPlayer = INDEXENT(i);

		if (FNullEnt(pPlayer))
			continue;
		if (!*STRING(pPlayer->v.netname))
			continue;
		if (pPlayer == pEdict)
			continue;
		switch (iState)
		{
		case -1:
			// Clients stored as ENTINDEX() of Players -1 so
			// this should work to get the correct CClient*
			pClient = gBotGlobals.m_Clients.GetClientByIndex(i - 1);

			if ((iGotRep = pBot->m_Profile.m_Rep.GetClientRep(pClient)) != -1)
			{
				if (iGotRep < 3)
					arrayNames.Add(STRING(pPlayer->v.netname));
			}
			break;
		case 0:
			arrayNames.Add(STRING(pPlayer->v.netname));
			break;
		case 1:
			pClient = gBotGlobals.m_Clients.GetClientByIndex(i - 1);

			if ((iGotRep = pBot->m_Profile.m_Rep.GetClientRep(pClient)) != -1)
			{
				if (iGotRep > 6)
					arrayNames.Add(STRING(pPlayer->v.netname));
			}
			break;
		case 2:
			if (pBot->IsEnemy(pPlayer))
				arrayNames.Add(STRING(pPlayer->v.netname));
			break;
		}
	}

	// no names left to use!?
	if (!arrayNames.IsEmpty())
	{
		assert(arrayNames.Size() > 0);

		const char* pName = arrayNames.Random();

		arrayNames.Clear();

		return pName;
	}

	return nullptr;
}

// Fill string, a neat function I made
// fills the points of a string with %l, %r, %whatever with readable text
bool BotFunc_FillString(char* string, const char* fill_point, const char* fill_with, const size_t max_len)
{
	// keep a big string to make sure everything fits
	size_t len = std::strlen(string) + 1;

	// store before and after strings, well put these in the final string

	if (fill_with == nullptr)
		return false;

	char* ptr = string;

	// Calculate the length of fill_point once before the loop
	const size_t fill_point_length = std::strlen(fill_point);

	// Keep searching for a point in the string
	while ((ptr = std::strstr(ptr, fill_point)) != nullptr)
	{
		static char temp[1024];
		// found a point
		char* before = static_cast<char*>(std::malloc(sizeof(char) * len));
		char* after = static_cast<char*>(std::malloc(sizeof(char) * len));

		if (before == nullptr || after == nullptr) {
			if (before != nullptr) {
				std::free(before);
				before = nullptr;
			}
			if (after != nullptr) {
				std::free(after);
				after = nullptr;
			}
			// handle the error, e.g., by throwing an exception or returning [APG]RoboCop[CL]
			throw std::bad_alloc();
		}

		// initialize them to empty (don't need to null terminate at the right point)
		std::memset(before, 0, len);
		std::memset(after, 0, len);

		const int start = reinterpret_cast<int>(ptr) - reinterpret_cast<int>(string);
		std::strncpy(before, string, start);

		// always null terminate the last possible character
		string[start] = 0;

		// Use fill_point_length inside the loop
		const size_t end = start + fill_point_length;
		std::strncpy(after, &string[end], len - end);
		after[len - end] = 0;

		// fill in new string and..
		// update len (string size may have INCREASED
		// if by more than 2* normal string size, could have overwritten
		// some precious memory!)
		len = snprintf(temp, sizeof(temp), "%s%s%s", before, fill_with, after);

		// fill string now with maximum length for string
		std::strncpy(string, temp, max_len - 1);
		string[max_len - 1] = 0;

		// MUST reset ptr incase new ptr is outside the string (if
		// string size was reduced)
		ptr = string;

		// free memory used
		std::free(before);

		before = nullptr;

		std::free(after);

		after = nullptr;
		/*

				int len = std::strlen(ptr+2);

				temp = NULL;

				if ( len > 0 )
				{
					// allocate the string size, will use less space and wont crash if too big :p
					temp = (char*)std::malloc(len + 1);
					std::strcpy(temp,ptr+2);
				}

				string[(int)ptr - (int)&string[0]] = 0;

				std::strcat(string,fill_with);

				if ( temp )
				{
					std::strcat(string,temp);
					std::free(temp);
				}
		*/
	}

	return true; // no point found (nothing to add) return true (string can be used)
}

bool CBot::builtTeleporterEntrance() const
{
	edict_t* pent = nullptr;

	while ((pent = UTIL_FindEntityByClassname(pent, "building_teleporter")) != nullptr)
	{
		if (pent->v.iuser1 == 1 && pent->v.euser2 == m_pEdict)
			return true;
	}

	return false;
}

bool CBot::builtTeleporterExit() const
{
	return getTeleporterExit() != nullptr;
}

edict_t* CBot::getTeleporterExit() const
{
	edict_t* pent = nullptr;

	while ((pent = UTIL_FindEntityByClassname(pent, "building_teleporter")) != nullptr)
	{
		if (pent->v.iuser1 == 2 && pent->v.euser2 == m_pEdict)
			return pent;
	}

	return pent;
}

int CBot::GetLadderDir(const bool bCheckWaypoint) const
// Get ladder direction: determines if the bot
// wants to go up, down, or stay.
// Returns -1 (down), 0 (stay), 1 (up).
{
	constexpr float CLIMB_THRESHOLD = 8.0f; // Threshold for climbing adjustments
	constexpr int INVALID_WAYPOINT = -1;    // Invalid waypoint identifier

	// Helper lambda to determine direction based on z-coordinates
	auto getDirection = [](const float targetZ, const float currentZ, const float threshold) -> int {
		if (targetZ > currentZ - threshold)
			return 1; // Up
		if (targetZ < currentZ)
			return -1; // Down
		return 0; // Stay
		};

	// Check if we should use the next waypoint
	if (bCheckWaypoint)
	{
		const int iNextWaypoint = GetNextWaypoint();
		if (iNextWaypoint != INVALID_WAYPOINT)
		{
			const Vector& vNextWptOrigin = waypoints[iNextWaypoint].origin;
			return getDirection(vNextWptOrigin.z, pev->origin.z, CLIMB_THRESHOLD);
		}
	}

	// Default to using the move-to vector
	return getDirection(m_vMoveToVector.z, pev->origin.z, CLIMB_THRESHOLD);
}

/*void CBot::TFC_UpdateFlagInfo()
{
	if (m_fUpdateFlagTime < gpGlobals->time)
	{
		m_fUpdateFlagTime = gpGlobals->time + 0.5f;
	}
	else
	{
		m_pFlag = UTIL_TFC_PlayerHasFlag(m_pEdict);
		m_bHasFlag = m_pFlag != nullptr;
	}
}*/

bool CBot::NotStartedGame()
// return false if bot hasn't been able to join the game yet
// if it cant join, it wont think, if it wont think it wont do anything except keep
// trying to join.
{
	// keep checking in NS if we havent joined a team because
	// a new round could have started and we will be back in the ready room!
	m_iTeam = GetTeam();

	if (m_bStartedGame == false)
		return true;

	switch (gBotGlobals.m_iCurrentMod)
	{
		/*case MOD_TFC:
			return FBitSet(pev->flags, FL_SPECTATOR) || !m_bChoseClass;
			//return !m_bChoseClass || (pev->max_health == 1.0);
			break;*/
	case MOD_HL_RALLY:
		return !m_bSelectedCar;
	case MOD_NS:

		// Not joined a team yet.
		if (m_iTeam != TEAM_MARINE && m_iTeam != TEAM_ALIEN)
		{
			return true;
		}

		return IsInReadyRoom();
	case MOD_BG:
		return !pev->playerclass && !pev->team;
	case MOD_TS:
		return false;
		//case MOD_COUNTERSTRIKE:
		//	break;
	default:
		break;
	}

	// a generic check...
	return FBitSet(pev->flags, FL_SPECTATOR);
}

void CBot::StartGame()
// do the neccesary stuff to start the game or join a team
// e.g, select vgui menus etc
{
	switch (gBotGlobals.m_iCurrentMod)
	{
		/*	case MOD_RS: // how the hell do you start a game in rival species!!!?!??
		switch ( this->m_iVguiMenu )
		{
		case 255:
		//FakeClientCommand(m_pEdict, "jointeam %d", gBotGlobals.TFC_getBestTeam(m_Profile.m_iFavTeam));
		break;
		}
			break;*/
	case MOD_HL_RALLY:

		/*if ( !m_bSelectedCar )
		{
		FakeClientCommand(m_pEdict,"menuselect 1");
		FakeClientCommand(m_pEdict,"menuselect %d",RANDOM_LONG(1,8));
		FakeClientCommand(m_pEdict,"menuselect 4");

		  FakeClientCommand(m_pEdict,"menuselect 1");
		  FakeClientCommand(m_pEdict,"menuselect 1");

			m_bSelectedCar = true;
		}*/

		break;
	case MOD_GEARBOX: // Support for OP4CTF [APG]RoboCop[CL]

		if (std::strncmp("op4ctf_", STRING(gpGlobals->mapname), 7) == 0 ||
			std::strncmp("op4cp_", STRING(gpGlobals->mapname), 6) == 0)
		{
			FakeClientCommand(m_pEdict, "jointeam 3");
			FakeClientCommand(m_pEdict, "selectchar 7");
			m_bStartedGame = true;
		}
		break;

		// team fortress
	/*case MOD_TFC:
	{
		switch (this->m_iVguiMenu)
		{
		case VGUI_MENU_TFC_TEAM_SELECT:

			if (m_fJoinServerTime + 5.0f < gpGlobals->time)
			{
				FakeClientCommand(m_pEdict, "jointeam %d", RANDOM_LONG(1, 4));
				// hack for team select bug
				this->m_iVguiMenu = VGUI_MENU_TFC_CLASS_SELECT;
			}

			FakeClientCommand(m_pEdict, "jointeam %d", gBotGlobals.TFC_getBestTeam(m_Profile.m_iFavTeam));
			break;
			//	default:
		case VGUI_MENU_TFC_CLASS_SELECT:
		{
			int iclass = gBotGlobals.TFC_getBestClass(m_Profile.m_iClass, pev->team);

			FakeClientCommand(m_pEdict, gBotGlobals.TFC_getClassName(iclass));

			m_bChoseClass = true;
		}
		break;
		case 0:

			if (m_fJoinServerTime + 5.0f < gpGlobals->time)
			{
				// hack for team select bug
				this->m_iVguiMenu = VGUI_MENU_TFC_TEAM_SELECT;
			}

			if (RANDOM_LONG(0, 10) == 0)
				PrimaryAttack();
			break;
		}
	}
	break;*/
	case MOD_BUMPERCARS:
	{
		FakeClientCommand(m_pEdict, "changeclass %d", RANDOM_LONG(1, 20));
		break;
	}
	// natural selection
	case MOD_NS:
	{
		// Find a team to join

		// setup bots final upgrade (e.g. grenade gun/hmg or onos/fade)
		/*m_iCombatInfo = (1<<(RANDOM_LONG(0,2)));

		// setup extra, e.g. wanting jetpack or armor
		switch ( RANDOM_LONG(0,2) )
		{
		case 1:
			SetWantCombatItem(BOT_COMBAT_WANT_JETPACK,true);
			break;
		case 2:
			SetWantCombatItem(BOT_COMBAT_WANT_ARMOR,true);
			break;
		default:
			break;
		}

		if ( RANDOM_LONG(0,1) )
			SetWantCombatItem(BOT_COMBAT_WANT_RESUPPLY,true);

		if ( RANDOM_LONG(0,1) )
			SetWantCombatItem(BOT_COMBAT_WANT_WELDER,true);

		if ( RANDOM_LONG(0,1) )
			SetWantCombatItem(BOT_COMBAT_WANT_MINES,true);*/

		if (gBotGlobals.IsCombatMap())
		{
			if (m_fCombatFitness > 0.0f)
			{
				if (m_pCombatBits != nullptr)
				{
					m_pCombatBits->setFitness(m_fCombatFitness);
					gBotGlobals.m_pCombatGA[m_iCombatTeam].addToPopulation(m_pCombatBits->copy());
					m_fCombatFitness = 0.0f;

					delete m_pCombatBits;
					m_pCombatBits = nullptr;
				}
			}
		}

		// allow time for bots to join after each other
		if (gBotGlobals.m_fNextJoinTeam > gpGlobals->time)
			return;

		if (m_Profile.m_iFavTeam == TEAM_AUTOTEAM)
		{
			FakeClientCommand(m_pEdict, "autoassign");
		}
		else
		{
			switch (m_Profile.m_iFavTeam)
			{
			case TEAM_ALIEN:
				FakeClientCommand(m_pEdict, "jointeamtwo");

				// if balance teams is set for bot then set fav team to other team
				// incase it can't join to balance the teams
				if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_BALANCE_TEAMS))
					m_Profile.m_iFavTeam = TEAM_MARINE;
				break;
			case TEAM_MARINE:
				FakeClientCommand(m_pEdict, "jointeamone");

				if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_BALANCE_TEAMS))
					m_Profile.m_iFavTeam = TEAM_ALIEN;

				break;
			}
		}

		m_iCombatTeam = 0;

		if (IsAlien())
			m_iCombatTeam = 1;

		if (gBotGlobals.IsCombatMap())
		{
			if (gBotGlobals.m_pCombatGA[m_iCombatTeam].canPick())
			{
				//				if (m_pCombatBits)
				delete m_pCombatBits;

				m_pCombatBits = static_cast<CIntGAValues*>(gBotGlobals.m_pCombatGA[m_iCombatTeam].pick());

				m_iCombatInfo = m_pCombatBits->get();
			}
			else
			{
				if (!m_pCombatBits || !m_pCombatBits->get() || m_iCombatInfo == m_pCombatBits->get())
				{
					m_iCombatInfo = RANDOM_LONG(0, BOT_COMBAT_WANT_SENUP3 * 2 - 1);

					//					if (m_pCombatBits)
					delete m_pCombatBits;

					m_pCombatBits = new CIntGAValues(m_iCombatInfo);
				}
				else
					m_iCombatInfo = m_pCombatBits->get();
			}
		}

		gBotGlobals.m_fNextJoinTeam = gpGlobals->time + 1.0f;

		SpawnInit(false);

		m_bStartedGame = true;

		return;
	}
	// international online soccer
	case MOD_IOS:
	{
		// was going to do IOS but bots came out on ios 3.0 :P
		switch (this->m_iVguiMenu)
		{
		case VGUI_MENU_IOS_SELECT_TEAM:
			break;
		case VGUI_MENU_IOS_SELECT_POSITION:
			break;
		}
	}
	break;
	case MOD_TS:
	{
		m_bStartedGame = true;
	}

	break;
	// battle grounds
	case MOD_BG:
	{
		// dont use vgui every frame.
		if (m_fNextUseVGUI > gpGlobals->time)
			break;

		m_fNextUseVGUI = gpGlobals->time + 1.0f;

		switch (this->m_iVguiMenu)
		{
		case VGUI_MENU_BG_SELECT_TEAM:
			// select the bots favourite/designated team
		{
			int iTeam = m_Profile.m_iFavTeam;

			// if team isn't valid then make iTeam 5. (keep it 1, 2 or 5 )
			if (iTeam < 1 || iTeam > 5 || iTeam == 3 || iTeam == 4)
				iTeam = 5;

			FakeClientCommand(m_pEdict, "jointeam %d", iTeam);
		}
		break;
		case VGUI_MENU_BG_SELECT_AMERICAN_CLASS:
		case VGUI_MENU_BG_SELECT_BRITISH_CLASS:
			// select a random class
			FakeClientCommand(m_pEdict, "joinclass %d", RANDOM_LONG(1, 3));
			// should have started the game now
			m_bStartedGame = true;

			m_fNextUseVGUI = gpGlobals->time + 3.0f;
			break;
		}
	}
	break;
	case MOD_DMC:
		FakeClientCommand(m_pEdict, "_firstspawn");
		m_bStartedGame = true;
		return;
	case MOD_WW:
		//std::sprintf(c_class, "%d", pBot->bot_class);
		//FakeClientCommand(m_pEdict, "classmenu", RANDOM_LONG(1, 9), nullptr);
		//FakeClientCommand(m_pEdict, "menuselect 1");
		FakeClientCommand(m_pEdict, "teammenu 5");
		FakeClientCommand(m_pEdict, "classmenu 0");
		m_bStartedGame = true;
		return;
	case MOD_SI:
		/*if (m_fJoinServerTime + 1.0f < gpGlobals->time)
		{
			// go into spectator mode if we're not already, to fix rejoin bug
			if (m_pEdict->v.view_ofs != g_vecZero)
				FakeClientCommand(m_pEdict, "spectate");
			break;
		}*/
		FakeClientCommand(m_pEdict, "setteam 3");
		FakeClientCommand(m_pEdict, "setmodel 3");
		m_bStartedGame = true;
		return;

		/*switch (this->m_iVguiMenu)
		{
		case MSG_SI_IDLE:
		{
			// go into spectator mode if we're not already, to fix rejoin bug
			if (m_pEdict->v.view_ofs != g_vecZero)
				FakeClientCommand(m_pEdict, "spectate");
			if (m_fJoinServerTime + 1.0f < gpGlobals->time)
				this->m_iVguiMenu = MSG_SI_TEAM_SELECT;  // force team selection
			break;
		}
		case MSG_SI_TEAM_SELECT:
		{
			this->m_iVguiMenu = MSG_SI_MODEL_SELECT;  // force model selection

			int iTeam = m_Profile.m_iFavTeam;
			// if team isn't valid then make iTeam 5. (keep it 1, 2 or 3 )
			if (iTeam < 1 || iTeam > 5 || iTeam == 3 || iTeam == 4)
				iTeam = 3;

			if (iTeam == -1)
			{
				// choose a random team
				if (iTeam[0] == iTeam[1])
					snprintf(iTeam, sizeof(iTeam), "%i", 3);
				// join team with least players
				else if (team[0] < team[1])
					snprintf(iTeam, sizeof(iTeam), "%i", 1);
				else if (team[0] > team[1])
					snprintf(iTeam, sizeof(iTeam), "%i", 2);
			}
			else    // forced to join a certain team
			{
				if (bot_team < 1)
					bot_team = 1;
				else if (bot_team > 3)
					bot_team = 3;
				snprintf(iTeam, sizeof(iTeam), "%i", bot_team);
			}
			//SERVER_PRINT( "%s will join team %s...\n", pBot->name, iTeam);
			// save our team
			bot_team = std::atoi(iTeam) - 1;
			FakeClientCommand(m_pEdict, "setteam");

			FakeClientCommand(m_pEdict, "setteam 3");
			break;
		}
		case MSG_SI_MODEL_SELECT:
		{
			this->m_iVguiMenu = MSG_SI_IDLE;  // switch back to idle

			f_create_time = gpGlobals->time;  // reset
			if (bot_class == -1)
			{   // random model for now
				sprintf(c_model, "%i", 3);
			}
			else
				sprintf(c_model, "%i", pBot->bot_class);
			bot_class = std::atoi(c_model) - 1;
			FakeClientCommand(m_pEdict, "setmodel");

			m_fJoinServerTime = gpGlobals->time;
			FakeClientCommand(m_pEdict, "setmodel 3");
			m_bStartedGame = true;
			break;
		}*/
	}

	// generic case, just press fire :)
	if (RANDOM_LONG(0, 100) < 50)
	{
		PrimaryAttack();
		m_bStartedGame = true;
		// set the boolean to say we've joined the game.
	}
}

eClimbType CBot::GetClimbType() const
// return a type of climbing or flying info
// if it is not BOT_CLIMB_NONE then the bot is
// trying to climb or fly
{
	if (m_pEnemy != nullptr)
		return BOT_CLIMB_NONE;

	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_NS:
		if (IsSkulk())
		{
			// if bot is sticking to a wall
			if (IsWallSticking())
				return BOT_CLIMB_WALL_STICKING;
			if (m_iCurrentWaypointIndex != -1 && m_iCurrentWaypointFlags & W_FL_WALL_STICK)
				return BOT_CLIMB_TRYING_WALL_STICK;
		}
		else if (IsLerk())
		{
			if (m_iCurrentWaypointIndex != -1)
			{
				if (m_iCurrentWaypointFlags & W_FL_LADDER)
					return BOT_CLIMB_FLYING;
				if (m_iCurrentWaypointFlags & W_FL_FLY)
					return BOT_CLIMB_FLYING;
				if (m_iCurrentWaypointFlags & W_FL_WALL_STICK)
					return BOT_CLIMB_FLYING;
			}
		}
		else if (IsFade())
		{
			if (m_iCurrentWaypointIndex != -1)
			{
				if (m_iCurrentWaypointFlags & W_FL_FLY)
					return BOT_CLIMB_FLYING;
				if (m_iCurrentWaypointFlags & W_FL_WALL_STICK)
					return BOT_CLIMB_FLYING;
			}
		}
		break;
	default:
		break;
	}

	// bot is already climbing a ladder
	if (IsOnLadder())
		return BOT_CLIMB_CLIMBING;

	// bot is about to climb a ladder but not on it yet
	if (m_iCurrentWaypointIndex != -1 && m_iCurrentWaypointFlags & W_FL_LADDER)
	{
		if (gBotGlobals.IsNS() && IsSkulk())
		{
			return BOT_CLIMB_TRYING_WALL_STICK;
		}

		return BOT_CLIMB_NOT_TOUCHING;
	}

	return BOT_CLIMB_NONE;
}

// What the bot holds, from the game itself: the numbers a player's own client gets (CHANGE 45).
hand::Read CBot::HandRead() const
{
	hand::Read r;
	if (gpGamedllFuncs == nullptr || m_pEdict == nullptr || m_pEdict->pvPrivateData == nullptr)
		return r;

	clientdata_t cd;
	std::memset(&cd, 0, sizeof cd);
	MDLL_UpdateClientData(m_pEdict, 1, &cd);

	constexpr int TS_GUN = 16;   // CTSGun's weapon id: the one item that holds all of TS's weapons
	if (cd.m_iId != TS_GUN)
		return r;
	r.ok = true;
	r.type = static_cast<int>(cd.vuser3.x);
	if (r.type != hand::NO_WEAPON)
	{
		r.clip = static_cast<int>(cd.vuser4.y);
		r.reserve = static_cast<int>(cd.vuser2.y);
		r.reloading = cd.vuser4.z != 0.0f;
	}
	return r;
}

// The reload key, only for what it loads. rcbot calls bare hands 36, which in TS is the Contender, a gun with a clip: a bot with nothing in its hands
// believed in an empty gun, asked for a reload on every way to cover, and walked about in the block of the fists (CHANGE 57).
bool CBot::Reload() const
{
	if (gBotGlobals.IsMod(MOD_TS) && !hand::reloads(HandRead()))
		return false;

	pev->button |= IN_RELOAD;
	return true;
}

// An empty gun in the hand is dropped, or with rcbot_kit_only put by for another of the kit (CHANGE 45, bot_hand.h).
void CBot::HandThink()
{
	if (m_Hand.nextLook > gpGlobals->time && m_Hand.nextLook < gpGlobals->time + 1.0f)
		return;
	m_Hand.nextLook = gpGlobals->time + hand::LOOK_EVERY;

	// a Mech sees to its own two weapons (CHANGE 13)
	if (pev->fuser4 != 0.0f)
	{
		m_Hand.wasSpent = false;
		return;
	}

	const hand::Read r = HandRead();
	const int iKnown = r.type == hand::NO_WEAPON ? 36 : r.type;   // rcbot calls bare hands 36

	// what it believes put right: it fought with its hands while it held a gun, and the other way round
	if (r.ok && m_pCurrentWeapon != nullptr && m_pCurrentWeapon->GetID() != iKnown && gBotGlobals.m_Weapons.GetWeapon(iKnown) != nullptr)
	{
		m_pCurrentWeapon = m_Weapons.GetWeapon(0);
		m_pCurrentWeapon->SetWeapon(iKnown, nullptr);
		m_pCurrentWeapon->UpdateWeapon(r.clip);
		m_pCurrentWeapon->setReserve(r.reserve);
		m_pCurrentWeapon->checkMaxClip(r.clip);
	}

	const bool bEnemy = m_pEnemy != nullptr && HasCondition(BOT_CONDITION_SEE_ENEMY);
	const hand::Act act = m_Hand.look(r, CVAR_GET_FLOAT("rcbot_kit_only") > 0.0f, bEnemy, gpGlobals->time);

	if (act.kind == hand::DROP)
		FakeClientCommand(m_pEdict, "drop");
	else if (act.kind == hand::SELECT)
		FakeClientCommand(m_pEdict, "weapon_%d", act.type);
}

void CBot::Think()
// Bot think
// without this function... bots will do nothing!
{
	static TraceResult tr;

	m_f3dVelocity = (pev->velocity + pev->basevelocity).Length();
	m_f2dVelocity = (pev->velocity + pev->basevelocity).Length2D();

	m_bLookForNewTasks = true;

	// Reset bots main forward move speed
	m_fMoveSpeed = 0.0f;

	// If stuck code has not overidden upspeed (while swimming)
	// reset it to 0
	if (m_fUpTime < gpGlobals->time)
		m_fUpSpeed = 0.0f;

	// Save last buttons held in incase some need to be held in after
	// resetting (for ladder climbing etc)
	m_iLastButtons = pev->button;

	// Bots must have this flag set at all times
	pev->flags |= FL_FAKECLIENT;

	// Reset the bots squad leader (even if it has a squad it will be updated after)
	m_pSquadLeader = nullptr;

	// If not started the game (e.g. not chosen team or class yet)
	// do it before continuing.
	if (NotStartedGame())
	{
		StartGame();

		return;
	}

	// Strategy's vehicle seats (CHANGE 31): a seated bot rides, and a gunner fights from its seat; nothing else of its think runs
	if (gBotGlobals.IsMod(MOD_TS) && StratOn() && VehThink())
		return;

	// Haven't added another goal waypoint to our list of failed waypoint goals
	// Clear the list so we have a chance of checking them again to see if we dont
	// fail them next time
	if (!m_FailedGoals.IsEmpty() && m_fNextClearFailedGoals < gpGlobals->time)
	{
		m_FailedGoals.Destroy();
		//m_fNextClearFailedGoals
	}

	// Does bot have a squad?
	if (m_stSquad)
	{
		// If I am not the leader of the squad update the squad leader
		if (!m_stSquad->IsLeader(m_pEdict))
			m_pSquadLeader = m_stSquad->GetLeader();
		else
		{
			// See if I have to say some stuff to my squad if I am leader
			// e.g. "let's move out!"
			if (!m_bSaidMoveOut && m_fNextUseSayMessage < gpGlobals->time)
			{
				switch (gBotGlobals.m_iCurrentMod)
				{
				case MOD_NS:
					Impulse(SAYING_8);
					break;
				default:
					FakeClientCommand(m_pEdict, "say_team \"Let's go!\"");
					break;
				}

				m_bSaidMoveOut = true;
				m_fNextUseSayMessage = gpGlobals->time + 5.0f;
			}
		}

		// If I am following a leader, check the conditions
		if (m_pSquadLeader)
		{
			// If the leader is alive update the condition, if it's a commander in NS
			// then we can't follow so assume not alive too...
			if (EntityIsAlive(m_pSquadLeader))
			{
				if ((gBotGlobals.IsNS() && EntityIsCommander(m_pSquadLeader)) || IsEnemy(m_pSquadLeader))
					UpdateCondition(BOT_CONDITION_SQUAD_LEADER_DEAD);
				else
					RemoveCondition(BOT_CONDITION_SQUAD_LEADER_DEAD);
			}
			else
				UpdateCondition(BOT_CONDITION_SQUAD_LEADER_DEAD);
		}
	}

	// Update condition if bot wants to leave the game
	if (!HasCondition(BOT_CONDITION_WANT_TO_LEAVE_GAME) && gBotGlobals.IsConfigSettingOn(BOT_CONFIG_BOTS_LEAVE_AND_JOIN))
	{
		if (WantToLeaveGame())
			UpdateCondition(BOT_CONDITION_WANT_TO_LEAVE_GAME);
	}

	//	try
	//	{
	m_fCombatFitness = pev->frags / static_cast<float>(m_iNumDeaths);

	// Not alive anymore
	if (!IsAlive())
	{
		constexpr bool feigned = false;

		/*if (gBotGlobals.IsMod(MOD_TFC))
		{
			feigned = pev->iuser3 == 1 && pev->playerclass == TFC_CLASS_SPY;
		}*/

		if constexpr (!feigned)
		{
			if (m_bNeedToInit)
			{
				m_iNumDeaths++;
				m_fSurvivalTime = gpGlobals->time - m_fSpawnTime;
				const int fragsSinceDeath = pev->frags - m_iNumFragsSinceDeath;
				int team = GetTeam();

				if (team < 0 || team >= MAX_TEAMS)
					team = 0;

				const int teamScoreSinceDeath = gBotGlobals.m_iTeamScores[team] - m_iPrevTeamScore;
				m_iPrevTeamScore = gBotGlobals.m_iTeamScores[team];

				const float fFitness = m_fSurvivalTime * 0.001f + static_cast<float>(fragsSinceDeath) * 0.2f + static_cast<float>(teamScoreSinceDeath) * 0.2f;

				m_GASurvival->setFitness(fFitness);

				// a roaming citizen's life says nothing about its weapons: kept out of what bots learn (CHANGE 8)
				if (gBotGlobals.IsMod(MOD_TS) && !IsRoamer())
				{
					m_pTSWeaponSelect->setFitness(fFitness);

					gBotGlobals.m_TSWeaponChoices.addToPopulation(m_pTSWeaponSelect->copy());
				}

				CGA* ga = &gBotGlobals.m_enemyCostGAsForTeam[team];

				IIndividual* newCopy = m_GASurvival->copy();

				ga->addToPopulation(newCopy);

				if (m_bUsedMelee)
				{
					ga = m_personalGA;

					m_pPersonalGAVals->setFitness(fFitness);

					newCopy = m_pPersonalGAVals->copy();

					ga->addToPopulation(newCopy);
					m_bUsedMelee = false;
				}

				SpawnInit(false);

				m_fSpawnTime = 0;

				/// doesn't work... ??
				// a roaming citizen buys nothing (CHANGE 8)
				if (gBotGlobals.IsMod(MOD_TS) && !IsRoamer() && CVAR_GET_FLOAT("rcbot_kit_only") <= 0.0f)   // (CHANGE 37)
				{
					FakeClientCommand(m_pEdict, "buy");
					FakeClientCommand(m_pEdict, "menuselect 7"); // buy random
				}
			}

			if (gBotGlobals.IsMod(MOD_TS))
			{
				// Bots that died together come back one after another (CHANGE 17). A respawn and what the plugins do with it cost
				// the server 5 to 25 ms: 30 in one frame were a freeze. A request the game refuses costs nothing and holds nobody up.
				static float s_fNextRespawn = 0.0f;

				if (s_fNextRespawn > gpGlobals->time + 1.0f)
					s_fNextRespawn = 0.0f; // a new map's clock

				if (m_fRespawnTime < gpGlobals->time && s_fNextRespawn <= gpGlobals->time)
				{
					FakeClientCommand(m_pEdict, "respawn");
					m_fRespawnTime = gpGlobals->time + 5.0f;

					if (IsAlive())
						s_fNextRespawn = gpGlobals->time + 0.1f;
				}
			}

			// keep pressing attack occasionally releasing attack key
			if (RANDOM_LONG(0, 1))
				pev->button = IN_ATTACK;
			else
				pev->button = 0;

			return;
		}
		//else
		//m_CurrentLookTask = BOT_LOOK_TASK_NONE;
	}

	if (m_fSpawnTime == 0.0f)
	{
		m_fSpawnTime = gpGlobals->time;
		m_iNumFragsSinceDeath = pev->frags;
		m_fPrevHealth = pev->health;

		m_vSpawnPosition.SetVector(pev->origin);
	}

	//	}
	//	catch (...)
	//	{
	//		BugMessage(NULL,"GOTCHA!!!! (respawn)");
	//	}

		//m_iLastCurrentWaypoint = m_iCurrentWaypointIndex;

	m_bNeedToInit = true;

	if (gBotGlobals.IsMod(MOD_TS))
		HandThink();   // the gun in its hand: empty, or none (CHANGE 45)

	//if (gBotGlobals.IsMod(MOD_TFC))
	//	m_fMaxSpeed = pev->maxspeed;

	if (m_stSquad)
	{
		if (m_stSquad->IsStealthMode())
			m_fIdealMoveSpeed = m_fMaxSpeed / 2;
	}

	if (gBotGlobals.IsNS() && IsCommander())
	{
		this->BotCommand();
		return;
	}

	// do some stuck check code...
	// (cant do if bot is an NS commander)
	// A commander still wants to have think time and press buttons

	//////////////////////
	// MOVE/LOOK CODE

	MonsterThink(); // hurt by a monster (CHANGE 16)

	// A roaming citizen's own upkeep comes first; while the plugin holds it, nothing else this
	// frame (RoamThink, CHANGE 8).
	if (IsRoamer() && RoamThink())
		return;

	WorkViewAngles();

	WorkMoveDirection();

	//////////////////////////////////////////////
	// Check if stuck and do stuff to get unstuck
	// if need be
	CheckStuck();
	///////////////////////////////////////////

	//// Thought a brief moment ago
	if (m_fLastThinkTime >= gpGlobals->time)
	{
		return;
	}

	m_fLastThinkTime = gpGlobals->time + m_fThinkTime;

	if (!HasCondition(BOT_CONDITION_SELECTED_GUN))
	{
		if (gBotGlobals.IsMod(MOD_TS))
		{
			if (gBotGlobals.m_TSWeaponChoices.canPick())
			{
				IIndividual* costs = gBotGlobals.m_TSWeaponChoices.pick();

				m_pTSWeaponSelect->freeMemory();
				delete m_pTSWeaponSelect;

				m_pTSWeaponSelect = static_cast<CBotGAValues*>(costs);
				m_pTSWeaponSelect->setFitness(0);

				// an individual with fewer values than a bot's weapon choice has (from learned data that did not load)
				if (m_pTSWeaponSelect->returnVector()->size() < 8)
				{
					// SeedTSWeaponSelectValues doesn't exist in this codebase; inline the
					// same seeding the DISABLE_WEAPON_LEARN branch right below already does
					// per-value, via add() (confirmed growing, ga.h: emplace_back) rather
					// than set() (bounds behavior on a short vector not confirmed safe), so
					// a short-from-bad-learned-data individual gets refilled to the full 8
					// values instead of being read out of bounds.
					m_pTSWeaponSelect->clear();
					for (unsigned iSeed = 0; iSeed < 8; iSeed++)
						m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1));
				}

				if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_DISABLE_WEAPON_LEARN))
				{
					m_pTSWeaponSelect->set(0, RANDOM_FLOAT(0, 1));
					m_pTSWeaponSelect->set(1, RANDOM_FLOAT(0, 1));
					m_pTSWeaponSelect->set(2, RANDOM_FLOAT(0, 1));
				}
				else
				{
					for (int i = 0; i < 3; i++)
					{
						const float fval = m_pTSWeaponSelect->get(i);

						if (fval < 0.0f)
							m_pTSWeaponSelect->set(i, 0.0f);
						else if (fval > 1.0f)
							m_pTSWeaponSelect->set(i, 1.0f);
					}
				}
			}
			else
			{
				m_pTSWeaponSelect->clear();

				// max 3 weapons
				m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1)); // 0
				m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1));
				m_pTSWeaponSelect->add(RANDOM_FLOAT(0, 1));

				// stunt (TS)
				m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1)); // 3
				m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1)); // 4
				m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1)); // 5
				m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1)); // 6
				m_pTSWeaponSelect->add(RANDOM_FLOAT(-1, 1)); // 7

				//for ( int i = 0; i < MAX_WEAPONS; i ++ )
				//	m_pTSWeaponSelect->add(RANDOM_FLOAT(0,1)); // start 8 num 37, 7+37 = 44 (45)// fire percent
			}

			// a roaming citizen is armed only when tsrp_roambots_weapons says so (CHANGE 8)
			// H9 (CHANGE 28): each value picks its weapon through H9_TSBotWeapon (bot_weapons.h), never TS's briefcase
			// Where rcbot_kit_only is 1 (Strategy) a bot carries its class's kit, given by the mode, and none of these (CHANGE 37)
			if (!gBotGlobals.IsConfigSettingOn(BOT_CONFIG_TS_KUNGFU) && (!IsRoamer() || RoamNow().bArmed) && CVAR_GET_FLOAT("rcbot_kit_only") <= 0.0f)
			{
				UTIL_makeTSweapon(m_pEdict, H9_TSBotWeapon(m_pTSWeaponSelect->get(0)));
				UTIL_makeTSweapon(m_pEdict, H9_TSBotWeapon(m_pTSWeaponSelect->get(1)));
				UTIL_makeTSweapon(m_pEdict, H9_TSBotWeapon(m_pTSWeaponSelect->get(2)));
			}

			RemoveCondition(BOT_CONDITION_DONT_CLEAR_OBJECTIVES);
			UpdateCondition(BOT_CONDITION_SELECTED_GUN);
		}
	}

	// Reset ideal move speed to max speed, can be changed in some tasks.
	m_fIdealMoveSpeed = m_fMaxSpeed;

	UpdateConditions();

	//try
	//{
	if (m_fUpdateVisiblesTime < gpGlobals->time)
	{
		m_fUpdateVisiblesTime = gpGlobals->time + m_Profile.m_fVisionTime;

		if (!UpdateVisibles())
		{
			if (m_fNextWorkRangeCosts < gpGlobals->time)
				m_fNextWorkRangeCosts = gpGlobals->time + 1.0f;
		}
	}

	//}
	//catch(...)
	//{
	//	BugMessage(NULL,"GOTCHA!!!! (update visibles)");
	//}

	// A Mech picks between its M60 and its rocket launcher (CHANGE 13)
	// or a man on foot between his gun and his launcher (CHANGE 38)
	if (m_Mech.isMech() || m_Mech.ownRl)
		MechThink();

	// the frag grenade of a Strategy kit (CHANGE 39)
	if (m_Mech.owns(frag::WPN) || m_Frag.watchTo > 0.0f)
		FragThink();

	// low cover, and fire where the enemy went out of sight (CHANGE 51)
	if (gBotGlobals.IsMod(MOD_TS))
		CoverThink();

	// a shot from somewhere, a live grenade (CHANGE 56)
	if (gBotGlobals.IsMod(MOD_TS))
		FightThink();

	// if no new buttons pressed before this statement
	// reset buttons
	if (m_iLastButtons == pev->button)
		pev->button = 0;

	////////////////////////////////////
	// MOD Specific set-up / per-frame
	//
	switch (gBotGlobals.m_iCurrentMod)
	{
		/*case MOD_TFC:

			if (pev->playerclass == TFC_CLASS_SPY && m_bIsDisguised)
			{
				if (ThrowingGrenade())
					StopMoving();
			}
			else if (!m_bHasFlag && pev->playerclass == TFC_CLASS_ENGINEER)
			{
				if (m_fNextCheckTeleporterExitTime < gpGlobals->time)
				{
					if (builtTeleporterExit() && !m_Tasks.HasSchedule(BOT_SCHED_MAKE_NEW_TELE_EXIT))
					{
						CRememberPosition* pos = m_vRememberedPositions.positionNearest(gBotGlobals.TFCGoals[m_iTeam].GetVector(), GetGunPosition());

						if (pos)
						{
							Vector v_dest = pos->getVector();
							float h = (v_dest - gBotGlobals.TFCGoals[m_iTeam].GetVector()).Length() + (v_dest - GetGunPosition()).Length();
							float g = (m_vTeleporter - gBotGlobals.TFCGoals[m_iTeam].GetVector()).Length() + (m_vTeleporter - GetGunPosition()).Length();

							if (h + 256.0f < g)
							{
								int iWpt = WaypointLocations.GetCoverWaypoint(v_dest, v_dest, &m_FailedGoals);

								if (iWpt != -1)
								{
									int iNewScheduleId = m_Tasks.GetNewScheduleId();

									//eBotTask iTask, int iScheduleId = 0, edict_t *pInfo = NULL, int iInfo = 0, float fInfo = 0, Vector vInfo = Vector(0,0,0), float fTimeToComplete = -1.0
									AddPriorityTask(CBotTask(BOT_TASK_TFC_BUILD_TELEPORT_EXIT, iNewScheduleId, NULL, 0, 0, Vector(0, 0, 0), 120.0));
									AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iWpt, -1));
									AddPriorityTask(CBotTask(BOT_TASK_TFC_DETONATE_EXIT_TELEPORT, iNewScheduleId));

									m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_MAKE_NEW_TELE_EXIT);
								}
							}
						}
					}

					m_fNextCheckTeleporterExitTime = gpGlobals->time + 10.0;
				}
			}

			if (
				DistanceFrom(pev->origin + pev->velocity.Normalize() * DistanceFrom(m_vMoveToVector, true), true) < 32.0f
				&& pev->velocity.Length2D() > 300
				&& (m_bHasFlag || (pev->playerclass == TFC_CLASS_SCOUT || pev->playerclass == TFC_CLASS_MEDIC)))
			{
				if (pev->movetype == MOVETYPE_WALK && !pev->waterlevel && pev->flags & FL_ONGROUND)
				{
					if (RANDOM_LONG(0, 5) == 0)
						Jump(); // bunny hop
				}
			}

			if ( (pev->playerclass == TFC_CLASS_SPY) && (m_fNextCheckFeignTime < gpGlobals->time) )
			{
				m_fNextCheckFeignTime = gpGlobals->time+1.0;

				vector<ga_value> weights;

				weights.emplace_back(m_GASurvival->get(16));
				weights.emplace_back(m_GASurvival->get(17));
				weights.emplace_back(m_GASurvival->get(18));
				weights.emplace_back(m_GASurvival->get(19));

				dec_feign->setWeights(weights);
				vector<ga_value> inputs;
				inputs.emplace_back(pev->health/pev->max_health);
				inputs.emplace_back((float)m_bIsDisguised);
				inputs.emplace_back((float)pev->iuser3);
				dec_feign->input(inputs);
				dec_feign->execute();

				if ( gBotGlobals.m_enemyCostGAsForTeam[team].canPick() )
				{
					IIndividual *costs = gBotGlobals.m_enemyCostGAsForTeam[team].pick();

					m_GASurvival->freeMemory();
					delete m_GASurvival;

					m_GASurvival = (CBotGAValues*)costs;
					m_GASurvival->setFitness(0);
				}

				if ( dec_feign->fired() )
					AddPriorityTask(BOT_TASK_TFC_FEIGN_DEATH);
			}
			TFC_UpdateFlagInfo();

			if (m_fNextUseSayMessage < gpGlobals->time)
			{
				// Shout for medic if less than 50% health
				if (pev->health < pev->max_health * 0.5)
				{
					FakeClientCommand(m_pEdict, "saveme");
					m_bAcceptHealth = true;
					m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(11.0, 13.0);
				}
			}
			break;*/
			//Sven Co-op 5.xx no longer supports Metamod [APG]RoboCop[CL]
			/*case MOD_SVENCOOP:
			{
				// check if im using the minigun
				// if its out of ammo then drop it as it will just slow me down
				if (m_pCurrentWeapon)
				{
					if (m_pCurrentWeapon->HasWeapon(m_pEdict))
					{
						if (m_pCurrentWeapon->GetID() == SVEN_WEAPON_MINIGUN)
						{
							// need to drop mini gun if out of ammo or trying to jump...
							if (m_pCurrentWeapon->OutOfAmmo() || pev->button & IN_JUMP || m_iCurrentWaypointFlags & W_FL_JUMP || m_iCurrentWaypointFlags & W_FL_CROUCHJUMP)
							{
								FakeClientCommand(m_pEdict, "drop");
							}
						}
					}
				}

				// keep checking for cover and shout for grenades
				if (m_pAvoidEntity && m_fNextCheckCover < gpGlobals->time)
				{
					char* szClassname = const_cast<char*>(STRING(m_pAvoidEntity->v.classname));
					bool is_grenade = UTIL_IsGrenadeRocket(m_pAvoidEntity);

					// run for cover from grenades and exploding robo grunts
					if (is_grenade || m_pAvoidEntity->v.deadflag != DEAD_NO && std::strcmp(szClassname, "monster_robogrunt") == 0)
					{
						// say "take cover" message
						FakeClientCommand(m_pEdict, "grenade");
						m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(8.0, 12.0);

						is_grenade = m_pAvoidEntity->v.owner == NULL ||
							m_pAvoidEntity->v.owner == m_pEdict ||
							!(m_pAvoidEntity->v.owner->v.flags & FL_CLIENT);
						// guess final position of grenade

						Vector v_src = EntityOrigin(m_pAvoidEntity);

						if (is_grenade)
						{
							//UTIL_TraceLine(v_src,v_src+m_pAvoidEntity->v.velocity*5.0,ignore_monsters,dont_ignore_glass,m_pAvoidEntity,&tr);
							//UTIL_TraceLine(tr.vecEndPos,tr.vecEndPos-Vector(0,0,800),ignore_monsters,dont_ignore_glass,m_pAvoidEntity,&tr);
							BotFunc_TraceToss(m_pAvoidEntity, NULL, &tr);

							RunForCover(tr.vecEndPos, true);
						}
						else
							RunForCover(v_src, true);

						int iCoverWpt = WaypointLocations.GetCoverWaypoint(pev->origin,tr.vecEndPos,&m_FailedGoals);

						if ( iCoverWpt != -1 )
						{
							AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,0,NULL,iCoverWpt,-2));
							m_fNextCheckCover = gpGlobals->time + 1.0;
						}
					}
				}

				if (m_fNextUseSayMessage < gpGlobals->time)
				{
					// Shout for medic if less than 50% health
					if (pev->health < pev->max_health * 0.5)
					{
						FakeClientCommand(m_pEdict, "medic");
						m_bAcceptHealth = true;
						m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(11.0, 13.0);
					}
				}
			}
			break;*/
	case MOD_NS:
	{
		const int iSpecies = pev->iuser3;

		// clamatius : getting Resources
		m_iResources = pev->vuser4.z / 100.0f;
		// clamatius : getting Experience
		m_iExperience = pev->vuser4.z;
		// ns get level from experience
		m_iLevel = NS_GetPlayerLevel(m_iExperience);

		if (IsGestating())
			return; // dont think if gestating

		if (gBotGlobals.IsNS() && m_iCurrentWaypointIndex != -1 && !(m_iCurrentWaypointFlags & W_FL_WALL_STICK))
		{
			if (IsWallSticking()) // dont want to wall stick if waypoint i want to use is not a wall stick waypoint
				Duck();
		}

		if (IsAlien())
		{
			if (m_iLastSpecies != iSpecies)
			{
				// changed species, might as well flush tasks for bot to get
				// more species specific tasks.
				m_Tasks.FlushTasks();
			}
			m_iLastSpecies = iSpecies;
		}

		edict_t* pCommander;

		if (IsMarine())
		{
			if (!gBotGlobals.IsCombatMap() && (pCommander = gBotGlobals.GetCommander()) != nullptr)
			{
				if (m_fNextUseSayMessage < gpGlobals->time)
				{
					// Shout for medic if less than 50% health
					if (pev->health < pev->max_health * 0.25f)
					{
						Impulse(10);
						m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(18.0f, 26.0f);

						// check out commander, give him a tip

						if (CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(pCommander))
							pClient->AddNewToolTip(BOT_TOOL_TIP_COMMANDER_HEALTH);
					}
				}
			}
			/*
			// keep checking for cover and shout for grenades
			if ( (m_fNextCheckCover < gpGlobals->time) && m_pAvoidEntity )
			{
				char *szClassname = (char*)STRING(m_pAvoidEntity->v.classname);

				// run for cover from grenades and exploding robo grunts
				if ( std::strcmp(szClassname,"sporegunprojectile") )
				{
					// say "take cover" message
					FakeClientCommand(m_pEdict,"grenade");
					m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(8.0,12.0);

					int iCoverWpt = WaypointLocations.GetCoverWaypoint(pev->origin,EntityOrigin(m_pAvoidEntity),&m_FailedGoals);

					if ( iCoverWpt != -1 )
					{
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,0,NULL,iCoverWpt,-2));
						m_fNextCheckCover = gpGlobals->time + 1.0;
					}
				}
			}*/
		}
	}
	break;
	case MOD_TS: //TODO: Add BOT_TASK_RELOAD to allow bots to reload sooner when attacking and running on a empty clip
	{
		/*if ( gBotGlobals.m_iForceTeam != -1 )
		{
			if ( !m_bSelectedCar ) // "hack"
			{
				FakeClientCommand(m_pEdict,"changeteam");
				FakeClientCommand(m_pEdict,"menuselect %d",gBotGlobals.m_iForceTeam);

				m_bSelectedCar = true;
			}
		}*/

		// keep checking for cover
		if (m_pAvoidEntity && m_fNextCheckCover < gpGlobals->time)
		{
			//char *szClassname = (char*)STRING(m_pAvoidEntity->v.classname);

			// run for cover from grenades and exploding robo grunts
			// (a live frag is DodgeThink's: here it was asked at each think anew, CHANGE 56)
			if (UTIL_IsGrenadeRocket(m_pAvoidEntity) &&
				(CVAR_GET_FLOAT("rcbot_dodge_grenades") <= 0.0f || std::strcmp(STRING(m_pAvoidEntity->v.classname), "grenade") != 0))
			{
				TraceResult traceResult;
				BotFunc_TraceToss(m_pAvoidEntity, nullptr, &traceResult);
				RunForCover(traceResult.vecEndPos, /* immediate */ true);
			}

			// cant get Damage message, do it manually
			if (!m_pEnemy && pev->health < m_fPrevHealth)
			{
				UTIL_MakeVectors(pev->v_angle);

				// make origin behind bot so it looks around
				constexpr float lookBehindDistance = 128.0f;

				Vector lookBehindOrigin = GetGunPosition() - gpGlobals->v_forward * lookBehindDistance;

				// Trigger a hurt event with the calculated position
				BotEvent(BOT_EVENT_HURT, nullptr, nullptr, lookBehindOrigin);
			}
		}
	}
	default:
		break;
	}

	///////////////////////////////////
	// per-frame condition updates
	//

	// Update see Waypoint condition
	if (m_iCurrentWaypointIndex == -1 || !(m_iCurrentWaypointFlags & W_FL_LADDER))
	{
		UTIL_TraceLine(pev->origin, m_vMoveToVector, ignore_monsters, ignore_glass, m_pEdict, &tr);

		if (tr.flFraction >= 1.0f)
		{
			UpdateCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT);
			m_fLastSeeWaypoint = 0.0f;

			// Strategy (CHANGE 29): a barricade is no brush, so the line above passes through it. A barricade of the other side's
			// (or nobody's) close in the way is remembered as a breakable door is, and IsEnemy has the bot shoot it down.
			const int iSelf = ENTINDEX(m_pEdict);

			if (gBotGlobals.IsMod(MOD_TS) && iSelf >= 1 && iSelf <= MAX_PLAYERS && StratOn() &&
				(g_fStratBlockNext[iSelf] <= gpGlobals->time || g_fStratBlockNext[iSelf] > gpGlobals->time + 1.0f))
			{
				g_fStratBlockNext[iSelf] = gpGlobals->time + ST_BLOCK_CHECK_EVERY;

				TraceResult trBlock;

				UTIL_TraceLine(pev->origin, m_vMoveToVector, dont_ignore_monsters, ignore_glass, m_pEdict, &trBlock);

				if (trBlock.flFraction < 1.0f && trBlock.pHit != nullptr && !trBlock.pHit->free &&
					std::strcmp(STRING(trBlock.pHit->v.classname), "st_building") == 0 && objplan::isBarricade(trBlock.pHit->v.iuser1) &&
					trBlock.pHit->v.team != pev->team && trBlock.pHit->v.takedamage != DAMAGE_NO &&
					(trBlock.vecEndPos - pev->origin).Length() < BLOCKING_DOOR_REACH)
				{
					m_pBlockingDoor = trBlock.pHit;
					m_fBlockingDoorTime = gpGlobals->time;
				}
			}
		}
		else
		{
			bool bRemove = true;

			if (tr.pHit)
			{
				// waypoint through a door I can walk through
				if (std::strcmp(STRING(tr.pHit->v.classname), "worldspawn") != 0)
					// not worldspawn
				{
					// if entity is moving or is a door...
					if (BotFunc_EntityIsMoving(&tr.pHit->v) ||
						std::strncmp(STRING(tr.pHit->v.classname), "func_door", 8) == 0)
						bRemove = false;

					// A TS door the map gave "maxdamage" takes damage (TS sets it DAMAGE_YES) and
					// shatters, and in a TS map most are named doors nothing ever opens: one in the
					// way, close, is remembered so IsEnemy has the bot shoot it down.
					if (gBotGlobals.IsMod(MOD_TS) &&
						std::strncmp(STRING(tr.pHit->v.classname), "func_door", 9) == 0 &&
						tr.pHit->v.takedamage != DAMAGE_NO &&
						(tr.vecEndPos - pev->origin).Length() < BLOCKING_DOOR_REACH)
					{
						m_pBlockingDoor = tr.pHit;
						m_fBlockingDoorTime = gpGlobals->time;
					}
				}
			}

			if (bRemove)
			{
				if (HasCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT))
					m_fLastSeeWaypoint = gpGlobals->time;

				RemoveCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT);
			}
			else
			{
				UpdateCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT);
				m_fLastSeeWaypoint = 0.0f;
			}
		}
	}
	else if (m_bMoveToIsValid)
		m_fLastSeeWaypoint = 0.0f;

	m_CurrentTask = m_Tasks.CurrentTask();

	bool bFollowLeader = true;

	bool bCanUpgrade = true;

	if (m_CurrentTask)
	{
		edict_t* pTaskEdict;

		if ((pTaskEdict = m_CurrentTask->TaskEdict()) != nullptr)
		{
			UTIL_TraceLine(pev->origin, EntityOrigin(pTaskEdict), ignore_monsters, ignore_glass, m_pEdict, &tr);

			if (tr.flFraction >= 1.0f)
				UpdateCondition(BOT_CONDITION_SEE_TASK_EDICT);
			else
				RemoveCondition(BOT_CONDITION_SEE_TASK_EDICT);
		}

		bFollowLeader = m_CurrentTask->Task() != BOT_TASK_FIND_PATH;

		if (m_CurrentTask->Task() == BOT_TASK_NORMAL_ATTACK)
		{
			if (m_pCurrentWeapon && m_pCurrentWeapon->IsMelee())
				bFollowLeader = false;

			// don't upgrade while attacking
			bCanUpgrade = false;
		}
	}

	//
	///////////////////////////////////////////////////

	// keep checking upgrades
	if (gBotGlobals.IsNS() && bCanUpgrade && gBotGlobals.IsCombatMap() && m_fUpgradeTime < gpGlobals->time)
	{
		AddPriorityTask(CBotTask(BOT_TASK_COMBAT_UPGRADE, 0));
		m_fUpgradeTime = gpGlobals->time + RANDOM_FLOAT(5.0f, 10.0f);
	}

	if (bFollowLeader && m_stSquad && m_pSquadLeader && HasCondition(BOT_CONDITION_SEE_SQUAD_LEADER) && !HasCondition(BOT_CONDITION_SQUAD_LEADER_DEAD))
	{
		// Dont follow waypoints if following a leader.

		const Vector vMoveTo = m_stSquad->GetFormationVector(m_pEdict);

		if (DistanceFrom(vMoveTo, true) > m_stSquad->GetSpread())
			SetMoveVector(vMoveTo);
		else
		{
			if (!UTIL_OnGround(&m_pSquadLeader->v))
				touchedWpt();
			StopMoving();
		}
	}
	else
	{
		if (IsSquadLeader())
			BotSquadLeaderThink();

		// Check if it's time to update the waypoint
		if (m_fUpdateWaypointTime < gpGlobals->time)
		{
			if (const bool waypointUpdated = BotNavigate_UpdateWaypoint(this); !waypointUpdated)
			{
				// TODO: Investigate potential crash here [APG]RoboCopCL]
				// Consider enabling StopMoving() if necessary to prevent further issues
				// StopMoving();
				m_fUpdateWaypointTime = gpGlobals->time + 0.5f;
			}
		}
	}

	if (m_pEnemy == nullptr)
	{
		// Make sure the bot's not shooting an enemy before listening to sounds.
		edict_t* pPlayer;

		if (GetClimbType() == BOT_CLIMB_NONE && (!PlayerStandingOnMe() && !StandingOnPlayer()) && m_fListenToSoundTime < gpGlobals->time && !m_iOrderType)
		{
			m_fListenToSoundTime = gpGlobals->time + m_fReactionTime + RANDOM_FLOAT(0.3f, 0.75f);

			if ((pPlayer = UTIL_UpdateSounds(pev)) != nullptr)
			{
				if (!m_Tasks.HasTask(BOT_TASK_LISTEN_TO_SOUND))
				{
					AddPriorityTask(CBotTask(BOT_TASK_LISTEN_TO_SOUND, 0, pPlayer, 0, RANDOM_FLOAT(2.0f, 3.0f)));
				}
			}
		}
		else if (m_fChatMessageTime < gpGlobals->time)
		{
			if (!m_Tasks.HasTask(BOT_TASK_TYPE_MESSAGE))
			{
				m_fChatMessageTime = gpGlobals->time + RANDOM_FLOAT(10, 20);//Use RANDOM_FLOAT instead? [APG]RoboCop[CL]

				if (RANDOM_LONG(0, 100) < gBotGlobals.m_iBotChatPercent)
				{
					BotChat(BOT_CHAT_IDLE, nullptr);
					gettingBored();
				}
			}
		}
		else
		{
			// Check if it's safe to reload
			if (m_fLastSeeEnemyTime > 0 && m_fLastSeeEnemyTime + 5.0f < gpGlobals->time) {

				// The clip is empty and there are rounds to load: it asked for a gun with none at all that could be reloaded, which there is
				// not (CHANGE 56). In TS the gun itself says so (CHANGE 45).
				const hand::Read gun = gBotGlobals.IsMod(MOD_TS) ? HandRead() : hand::Read();

				if (gun.ok ? hand::isGun(gun.type) && !gun.reloading && gun.clip <= 0 && gun.reserve > 0 :
					m_pCurrentWeapon && m_pCurrentWeapon->NeedToReload()) {
					AddPriorityTask(CBotTask(BOT_TASK_RELOAD));
					m_fLastSeeEnemyTime = 0.0f;
				}
				else {
					m_fLastSeeEnemyTime = 0.0f;
				}
			}
		}
	}
	else
	{
		m_fChatMessageTime = gpGlobals->time + 5.0f;
		m_fLastSeeEnemyTime = gpGlobals->time;
	}

	if (m_stSquad)
	{
		if (m_stSquad->IsProneMode())
		{
			// if isn't proning then prone , depending on mod
			if (m_iTS_State != TS_State_Stunt && gBotGlobals.IsMod(MOD_TS))
				AltButton();
		}

		if (m_stSquad->IsCrouchMode())
		{
			Duck();
		}

		if (!m_stSquad->SquadCanShoot())
		{
			UpdateCondition(BOT_CONDITION_CANT_SHOOT);
		}
		else
			RemoveCondition(BOT_CONDITION_CANT_SHOOT);
	}

	// Remove this condition, will be updated in tasks
	RemoveCondition(BOT_CONDITION_CANT_SHOOT);

	// Its objective post, before the enemy of the last think is forgotten (CHANGE 11)
	ObjUpkeep();

	///////////////////////
	// Reset enemy
	//
	// Reset enemy so we can make sure it loses enemy if normal_attack cant update it
	m_pEnemy = nullptr;
	////////////////////////////////
	// Task Code
	DoTasks();

	// done tasks
	RemoveCondition(BOT_CONDITION_TASK_EDICT_PAIN);

	//try
	//{
	///////////////////////////////
	// Get New Task
	if (m_bLookForNewTasks)
	{
		LookForNewTasks();
	}
	//}

	//catch(...)
	//{
	//	BugMessage(NULL,"GOTCHA!!!! (m_bLookForNewTasks)");
	//}

	/*try
	{*/

	///////////////////////
	// Find an enemy
	if (WantToFindEnemy())
	{
		// we can find an enemy...
		m_pEnemy = FindEnemy();
	}
	else
		m_pEnemy = nullptr;
	//}

	/*catch(...)
	{
		BugMessage(NULL,"GOTCHA!!!! (FindEnemy)");
	}*/

	if (gBotGlobals.IsNS())
	{
		// check my last species in NS
		// this is so we can check if we have evolved successfully.
		m_iLastSpecies = pev->iuser3;
	}

	/*
		if ( bAimStopMoving )
			StopMoving();
	*/
	return;
}

////////////////////////////////////////////////////////////////////////////////
// ROAMING CITIZENS (rcbot-patch CHANGE 8)
//
// tsrp_roambots.sma fills a roleplay map with citizens: bots that walk the public streets at a
// walk, stop now and then, and fight only when they have to. While it runs them it holds the
// server cvar tsrp_roambots_active at 1 (0 at any other time, and on every other map), and then
// every bot is a roamer. The plugin's cvars carry the rest:
//   tsrp_roambots_speed            the walk, in units a second (120: the TS client's walk key,
//                                  cl_movespeedkey 0.3 x cl_forwardspeed 400)
//   tsrp_roambots_weapons          0: no weapons made for a roamer; 1: armed as usual. A roamer
//                                  never buys
//   tsrp_roambots_pause            the chance, in percent, of a pause before each walk
//   tsrp_roambots_defend           1: a roamer someone hurts fights that one back, with its
//                                  hands, until he dies or leaves or lets it be
//   tsrp_roambots_defend_time      how long, in seconds, it goes on without being hurt again
//                                  before it lets him be (ROAM_DEFEND_TIME without the cvar)
//   tsrp_roambots_insurgency       1: the citizens are insurgents, hostile to players
//   tsrp_roambots_insurgent_team   0: insurgents are set on every player who is not a bot (with the
//                                  teams in use, on every bot of another team too); a team number:
//                                  only on the players of that team (pev->team), and with the teams
//                                  in use on its bots
// They are read once a second. A cvar that does not exist reads 0, so a server without the
// plugin has no roamers and nothing here changes how its bots play.
//
// A roamer's goals are random waypoints between ROAM_GOAL_NEAREST and ROAM_GOAL_FARTHEST away
// (any distance when none comes up), never a ladder, lift, jump, crouch or teleport waypoint.
// The map's waypoints say where it may walk: a roleplay map gives its citizens waypoints only in
// its public streets and halls (export-map\h9_tsrp_newbyzantium\roamwaypoints.mjs).
//
// GETTING ANYWHERE. Progress is distance, not speed: a citizen pressing into a wall, or turning on
// the spot, has speed and goes nowhere. RoamCheckProgress keeps where the roamer last got to, and
// when; ROAM_PROGRESS_DISTANCE away from there is progress. A pause, a wait, a fight and the
// plugin's hold are no lack of it. After ROAM_REGOAL_AFTER seconds without progress the roamer
// gives its goal up for another; after ROAM_UNSTICK_AFTER it asks the plugin to move it, quietly,
// to another part of the city (the server command "tsrp_roambots_unstick <entity index>"), and
// asks again every ROAM_UNSTICK_AGAIN seconds until it has got somewhere. RCBot's own stuck check
// never kills a roamer for standing still, and a roamer never jumps or ducks: jumping and
// crouching on the spot is what kept a blocked citizen out of that check for ever.
//
// FIGHTING BACK. TS sends no Damage message, so RCBot's hurt event never names anyone; TS's
// TakeDamage leaves what hurt a player in pev->dmg_inflictor. A roamer hurt since the last frame
// takes the player behind that entity (the entity itself, or the player who threw it) for its
// attacker: IsEnemy is true for him (RoamIsEnemy), the roamer turns to him, wields its fists
// ("weapon_0") and fights with its hands whatever it carries, runs while it fights, and walks on
// when it no longer sees him. It forgets him once he is dead (the life he comes back to did
// nothing to it), once he has left, and once he has not hurt it for tsrp_roambots_defend_time
// seconds; its own next life starts with no attacker (SpawnInit). Another bot's stray blow makes
// no attacker, so one fight starts no brawl.
//
// INSURGENTS. While tsrp_roambots_insurgency is on, the plugin dresses and arms the citizens, and
// every roamer also takes the players tsrp_roambots_insurgent_team names for enemies and fights
// them with what it carries. With the teams in use (CHANGE 14) that is every player and every bot
// that is not on the roamer's own team, and the ones of its own team are never enemies.
//
// THE PLUGIN'S HOLD. While two citizens stop to talk, the plugin holds them with FL_FROZEN and
// turns them to face each other: a roamer with FL_FROZEN stands, presses nothing and leaves its
// view as the plugin set it (RoamThink).
//
// FACTIONS (CHANGE 15). A roamer tsrp_roambots_factions lists is a bot of a faction, the Middle Sea
// Republic's or the Insurrection's, armed by the plugin. Its enemies are the players and bots of the
// teams the plugin gives it, whatever the insurgency is, and its attacker, unless he is of its own team:
// it never fights one of its own team. It fights with its weapons, never with its hands, and reloads.
// Its goals are waypoints inside the towns the plugin gives it (RoamGoalIn), so it walks back to them
// when it stands outside; with none, or no waypoint it may use in them, it goes anywhere.
// While a siege lasts the plugin lists the citizens too, for the side each fights for, and keeps the
// bots of both sides to the town in siege (CHANGE 22).

// MONSTERS (CHANGE 16)
//
// The adventure plugin (msscript) marks each living monster that fights players, and says in the cvar msscript_hostiles how many
// there are. To every bot such a monster is an enemy: on a roleplay map to a citizen and to a faction's bot alike, on an
// adventure map and any other to every bot. It is fought with what the bot has in hand, a citizen's fists included.
static bool MonstersAbout()
{
	static float s_fNext = 0.0f;
	static bool s_bAbout = false;

	if (gpGlobals->time >= s_fNext || s_fNext > gpGlobals->time + 1.0f) // or a new map's clock
	{
		s_fNext = gpGlobals->time + 0.5f;
		s_bAbout = CVAR_GET_FLOAT("msscript_hostiles") > 0.0f;
	}

	return s_bAbout;
}

// Hurt since the last frame by a monster, or by what it threw: the bot turns to it, and its eyes do the rest (IsEnemy). A soldier's
// blow is noted first, whatever the monsters are (CHANGE 23).
void CBot::MonsterThink()
{
	const float fBefore = m_fMonsterHealth;

	m_fMonsterHealth = pev->health;

	if (pev->health >= fBefore)
		return;

	SoldierNoteAttacker(pev->dmg_inflictor);

	if (m_pEnemy != nullptr || !MonstersAbout())
		return;

	edict_t* pAttacker = pev->dmg_inflictor;

	if (pAttacker != nullptr && !EntityIsHostileMonster(pAttacker))
		pAttacker = pAttacker->v.owner;

	if (EntityIsHostileMonster(pAttacker) && EntityIsAlive(pAttacker))
		AddPriorityTask(CBotTask(BOT_TASK_FACE_EDICT, 0, pAttacker, 0, 1.0f));
}

// APOLLO RP'S SOLDIERS (CHANGE 23)
//
// The adventure plugin (msscript, guards.cpp) puts Apollo RP's soldiers into a roleplay map: guards at the posts of a town and hunters
// sent after a wanted player. Each is a monster with "ms_guard" in its noise1 and its side in its team: 1 the Middle Sea Republic,
// 2 the Insurrection, 3 the Proletarians, 100 and over a player-made faction. Its race is no enemy of players, so it carries no
// ms_hostile mark (CHANGE 16). Which bots it shoots Apollo RP says in arp_h9_guard_foes, "<side>:<edict index>,<edict index>;..."
// for each side. A soldier is a bot's enemy:
//   - when it hurt the bot in the last SOLDIER_HURT_TIME seconds of this life, unless it is of the bot's own side; any bot, a citizen
//     too, which fights no other soldier;
//   - for a faction roamer (CHANGE 15), when the soldier's side 1 to 3 is among the sides the roamer is hostile to; a soldier of a
//     player-made faction, whose number RCBot does not have (tsrp_roambots_sides gives the clients' sides, not the factions'), when
//     arp_h9_guard_foes lists the roamer among the foes of the soldier's side;
//   - never of a bot of its own side (1 to 3: the bot's side, RoamSide).
// It is fought as a monster is: at the middle of its box (EntityOrigin), a citizen with the gun it holds.
namespace
{
	constexpr float SOLDIER_HURT_TIME = 30.0f; // how long a bot fights the soldier that hurt it without being hurt again
	constexpr int SOLDIER_SIDES = 32;          // the most sides arp_h9_guard_foes is read for

	struct SoldierFoes
	{
		int iSides = 0;
		int iSide[SOLDIER_SIDES] = {};
		unsigned char bFoe[SOLDIER_SIDES][MAX_PLAYERS + 1] = {};
	};

	// arp_h9_guard_foes, read once a second: for each side, the clients its soldiers shoot
	const SoldierFoes& SoldierFoesNow()
	{
		static float s_fNext = 0.0f;
		static SoldierFoes s_Foes;

		if (gpGlobals->time >= s_fNext || s_fNext > gpGlobals->time + 2.0f) // or a new map's clock
		{
			s_fNext = gpGlobals->time + 1.0f;
			s_Foes = SoldierFoes();

			const char* p = CVAR_GET_STRING("arp_h9_guard_foes");

			while (p != nullptr && *p)
			{
				while (*p == ' ' || *p == ';')
					p++;

				if (!*p)
					break;

				char* pEnd = nullptr;
				const long lSide = std::strtol(p, &pEnd, 10);
				int iAt = -1;

				p = pEnd;

				if (*p == ':')
				{
					p++;

					for (int i = 0; i < s_Foes.iSides && iAt < 0; i++)
						if (s_Foes.iSide[i] == lSide)
							iAt = i;

					if (iAt < 0 && lSide > 0 && s_Foes.iSides < SOLDIER_SIDES)
					{
						iAt = s_Foes.iSides++;
						s_Foes.iSide[iAt] = static_cast<int>(lSide);
					}
				}

				while (*p && *p != ';')
				{
					const long lFoe = std::strtol(p, &pEnd, 10);

					if (pEnd == p)
					{
						p++;
						continue;
					}

					p = pEnd;

					if (iAt >= 0 && lFoe >= 1 && lFoe <= MAX_PLAYERS)
						s_Foes.bFoe[iAt][lFoe] = 1;
				}
			}
		}

		return s_Foes;
	}

	// Whether the soldiers of a side shoot this client (arp_h9_guard_foes)
	bool SoldierShoots(const int iSide, const edict_t* pClient)
	{
		const SoldierFoes& foes = SoldierFoesNow();
		const int iSlot = ENTINDEX(const_cast<edict_t*>(pClient));

		for (int i = 0; i < foes.iSides; i++)
			if (foes.iSide[i] == iSide)
				return iSlot >= 1 && iSlot <= MAX_PLAYERS && foes.bFoe[i][iSlot] != 0;

		return false;
	}
}

// Whether a soldier is of this bot's side: a soldier of the Middle Sea Republic, the Insurrection or the Proletarians and a bot whose
// side (its team, RoamSide) is the same
bool CBot::SoldierOwnSide(const edict_t* pSoldier) const
{
	const int iSide = pSoldier->v.team;

	// in Strategy the side is the team, however many sides fight (CHANGE 48)
	if (StratOn() && !IsRoamer() && objplan::isSide(iSide))
		return pev->team == iSide;

	return iSide >= 1 && iSide <= 3 && RoamSide(m_pEdict) == iSide;
}

// The soldier that hurt it, or the soldier behind what hurt it, becomes the one it fights back; one not fighting yet turns to it.
void CBot::SoldierNoteAttacker(edict_t* pInflictor)
{
	edict_t* pSoldier = pInflictor;

	if (pSoldier != nullptr && !EntityIsSoldier(pSoldier))
		pSoldier = pSoldier->v.owner;

	if (pSoldier == nullptr || FNullEnt(pSoldier) || !EntityIsSoldier(pSoldier) || !EntityIsAlive(pSoldier) || SoldierOwnSide(pSoldier))
		return;

	if (pSoldier != SoldierAttacker() && m_pEnemy == nullptr)
		AddPriorityTask(CBotTask(BOT_TASK_FACE_EDICT, 0, pSoldier, 0, 1.0f));

	m_pSoldierHurt = pSoldier;
	m_iSoldierHurtSerial = pSoldier->serialnumber;
	m_fSoldierHurtTime = gpGlobals->time;
}

// The soldier that hurt it in the last SOLDIER_HURT_TIME seconds while it lives; an edict another entity has taken since is not it.
edict_t* CBot::SoldierAttacker() const
{
	if (m_pSoldierHurt == nullptr || m_pSoldierHurt->free || m_pSoldierHurt->serialnumber != m_iSoldierHurtSerial ||
		!EntityIsSoldier(m_pSoldierHurt) || !EntityIsAlive(m_pSoldierHurt) || gpGlobals->time - m_fSoldierHurtTime > SOLDIER_HURT_TIME ||
		gpGlobals->time < m_fSoldierHurtTime)
		return nullptr;

	return m_pSoldierHurt;
}

// Whether a soldier is this bot's enemy (APOLLO RP'S SOLDIERS, above)
bool CBot::SoldierIsEnemy(edict_t* pEntity) const
{
	if (pEntity->v.takedamage == DAMAGE_NO || (pEntity->v.effects & EF_NODRAW) || !EntityIsAlive(pEntity) || SoldierOwnSide(pEntity))
		return false;

	if (pEntity == SoldierAttacker())
		return true;

	const int iHostile = RoamFactionHostile();

	if (iHostile < 0)
		return false; // a citizen, and any bot that is no faction roamer: the one that hurt it alone

	const int iSide = pEntity->v.team;

	if (iSide >= 1 && iSide <= 3)
		return (iHostile & (1 << (iSide - 1))) != 0;

	return iSide > 3 && SoldierShoots(iSide, m_pEdict);
}

bool CBot::IsRoamer() const
{
	return RoamNow().bOn;
}

// A roamer's next schedule: a pause now and then, then a walk to a random goal.
void CBot::RoamLookForNewTasks()
{
	const RoamSettings& roam = RoamNow();
	const int iSchedule = m_Tasks.GetNewScheduleId();

	m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

	// set on a player it does not see, or sent to one: its way leads to him (CHANGE 20)
	if (m_pRoamSeeks != nullptr)
	{
		m_vRoamSeekFrom = EntityOrigin(m_pRoamSeeks);

		// the player it follows (CHANGE 21): beside him it stands and looks about, and with nothing between them it goes straight
		if (RoamFollows() && RoamStraightTo(m_pRoamSeeks))
		{
			if ((m_vRoamSeekFrom - pev->origin).Length2D() <= ROAM_FOLLOW_NEAR)
			{
				const float fYaw = RANDOM_FLOAT(-180.0f, 180.0f) * (3.14159265f / 180.0f);
				const Vector vLook = pev->origin + pev->view_ofs + Vector(std::cos(fYaw), std::sin(fYaw), 0.0f) * 256.0f;

				AddTask(CBotTask(BOT_TASK_WAIT_AND_FACE_VECTOR, iSchedule, nullptr, 0, RANDOM_FLOAT(1.5f, 4.0f), vLook));
			}
			else
				AddTask(CBotTask(BOT_TASK_MOVE_TO_VECTOR, iSchedule, nullptr, 0, ROAM_FOLLOW_NEAR, m_vRoamSeekFrom));
			return;
		}

		const int iNear = NearestWaypointToOrigin(m_vRoamSeekFrom, m_iLastFailedWaypoint, &m_FailedGoals);

		if (iNear != -1 && iNear != m_iCurrentWaypointIndex)
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iSchedule, nullptr, iNear, -1));
		else
			AddTask(CBotTask(BOT_TASK_FACE_EDICT, iSchedule, m_pRoamSeeks, 0, 1.0f));
		return;
	}

	if (RANDOM_LONG(1, 100) <= roam.iPause)
	{
		// stand and look one way for a while, at eye height
		const float fYaw = RANDOM_FLOAT(-180.0f, 180.0f) * (3.14159265f / 180.0f);
		const Vector vLook = pev->origin + pev->view_ofs + Vector(std::cos(fYaw), std::sin(fYaw), 0.0f) * 256.0f;

		AddTask(CBotTask(BOT_TASK_WAIT_AND_FACE_VECTOR, iSchedule, nullptr, 0, RANDOM_FLOAT(ROAM_PAUSE_LEAST, ROAM_PAUSE_MOST), vLook));
	}

	const int iGoal = RoamGoal();

	if (iGoal != -1)
		AddTask(CBotTask(BOT_TASK_FIND_PATH, iSchedule, nullptr, iGoal, -1));
	else
		AddTask(CBotTask(BOT_TASK_WAIT, iSchedule, nullptr, 0, 2.0f));
}

// A random waypoint for a roamer to walk to, or -1 when the map has none it may use: for a faction
// roamer one inside its towns, anywhere when they hold none it may use (CHANGE 15).
int CBot::RoamGoal()
{
	const int iTowns = RoamFactionTowns();
	const int iGoal = RoamGoalIn(iTowns);

	if (iGoal == -1 && iTowns != 0)
		return RoamGoalIn(0);

	return iGoal;
}

// A random waypoint 512 to 3072 units away, any distance when 64 tries find none; with towns (bits of
// tsrp_roambots_town_boxes) only one inside them, looked for through every waypoint when the tries find
// none there. -1 for none. A bot in a siege (ROAM_SIEGE) is sent to waypoints that "open later" as well: those behind a town's
// police gates, which are shut in peace (CHANGE 22). Its way there still goes only through what is open (bot_navigate.cpp).
int CBot::RoamGoalIn(const int iTowns)
{
	extern int num_waypoints;

	if (num_waypoints < 1)
		return -1;

	const RoamSettings& roam = RoamNow();

	const int iNotGoal = W_FL_DELETED | W_FL_LADDER | W_FL_LIFT | W_FL_JUMP | W_FL_CROUCH | W_FL_TELEPORT |
		W_FL_UNREACHABLE | W_FL_AIMING | W_FL_WAIT_FOR_LIFT | W_FL_FLY | W_FL_HUMAN_TOWER |
		((iTowns & ROAM_SIEGE) ? 0 : W_FL_OPENS_LATER);

	int iAnyDistance = -1;

	for (int iTry = 0; iTry < ROAM_GOAL_TRIES; iTry++)
	{
		const int iWpt = RANDOM_LONG(0, num_waypoints - 1);

		if (waypoints[iWpt].flags & iNotGoal)
			continue;
		if (iWpt == m_iCurrentWaypointIndex || m_FailedGoals.IsMember(iWpt))
			continue;
		if (iTowns != 0 && !RoamInTowns(roam, waypoints[iWpt].origin, iTowns))
			continue;

		const float fDistance = (waypoints[iWpt].origin - pev->origin).Length();

		if (fDistance >= ROAM_GOAL_NEAREST && fDistance <= ROAM_GOAL_FARTHEST)
			return iWpt;

		if (iAnyDistance == -1)
			iAnyDistance = iWpt;
	}

	if (iAnyDistance == -1 && iTowns != 0)
	{
		// a town of few waypoints among many: every one, from a random start
		const int iStart = RANDOM_LONG(0, num_waypoints - 1);

		for (int k = 0; k < num_waypoints; k++)
		{
			const int iWpt = (iStart + k) % num_waypoints;

			if (waypoints[iWpt].flags & iNotGoal)
				continue;
			if (iWpt == m_iCurrentWaypointIndex || m_FailedGoals.IsMember(iWpt))
				continue;
			if (RoamInTowns(roam, waypoints[iWpt].origin, iTowns))
				return iWpt;
		}
	}

	return iAnyDistance;
}

// A roamer's own upkeep, every frame while it is alive and before it looks or moves: where it has
// got to, who hurt it, and the plugin's hold. True while the plugin holds it: it then stands, and
// Think goes no further this frame, so its view stays as the plugin set it.
bool CBot::RoamThink()
{
	const RoamSettings& roam = RoamNow();
	const float fNow = gpGlobals->time;

	// a new life, or a new map's clock: everything is counted from here
	if (!m_bRoamStarted || m_fRoamProgressTime > fNow)
	{
		m_bRoamStarted = true;
		m_vRoamLastOrigin = pev->origin;
		m_fRoamHealth = pev->health;
		RoamProgressFrom(fNow);
	}

	// Farther in one frame than anyone walks or falls: a portal took it, or the plugin placed it
	// somewhere else. The way it was walking starts from somewhere it no longer is.
	if ((pev->origin - m_vRoamLastOrigin).Length() > ROAM_MOVED_AWAY)
	{
		RoamForgetWay();
		RoamProgressFrom(fNow);
	}

	m_vRoamLastOrigin = pev->origin;

	// hurt since the last frame: by whatever TS says hurt it
	if (pev->health < m_fRoamHealth && roam.bDefend)
		RoamNoteAttacker(pev->dmg_inflictor);

	m_fRoamHealth = pev->health;

	// Its attacker forgotten: he has left the server (whoever has his slot now did nothing), he is
	// dead (the life he comes back to did nothing either), or he has let it be for a while.
	if (m_pRoamAttacker != nullptr && (RoamAttacker() == nullptr || !EntityIsAlive(m_pRoamAttacker) ||
		fNow - m_fRoamHurtTime > roam.fDefendTime))
		m_pRoamAttacker = nullptr;

	// an enemy who is one no longer (he was spared, the plugin took the bot off him, his bounty is gone) is let be (CHANGE 20)
	if (m_pEnemy != nullptr && !FNullEnt(m_pEnemy) && (m_pEnemy->v.flags & FL_CLIENT) && !RoamIsEnemy(m_pEnemy))
		m_pEnemy = nullptr;

	// fighting its attacker back with its hands: TS wields them on "weapon_0" (a faction roamer or an insurgent fights armed)
	if (!RoamFightsArmed() && m_pEnemy != nullptr && (m_pEnemy == m_pRoamAttacker || m_pEnemy == RoamTarget()) && !RoamHoldsMelee() &&
		m_fRoamNextFists <= fNow)
	{
		m_fRoamNextFists = fNow + ROAM_FISTS_AGAIN;
		FakeClientCommand(m_pEdict, "weapon_0");
	}

	// Held by the plugin (FL_FROZEN) while two citizens talk: it stands, presses nothing and leaves
	// its view alone, and standing so is no lack of progress.
	if (pev->flags & FL_FROZEN)
	{
		StopMoving();
		m_fStrafeSpeed = 0.0f;
		pev->button = 0;
		RoamProgressFrom(fNow);
		return true;
	}

	if (RoamSeek(fNow))
		return true;

	RoamCheckProgress(fNow);

	return false;
}

// The client of an edict index while he is on the server and alive; null for none (CHANGE 20).
edict_t* CBot::RoamLivingClient(const int iSlot) const
{
	if (iSlot < 1 || iSlot > gpGlobals->maxClients)
		return nullptr;

	edict_t* pClient = INDEXENT(iSlot);

	if (pClient == nullptr || pClient == m_pEdict || pClient->free || !(pClient->v.flags & FL_CLIENT) || !EntityIsAlive(pClient))
		return nullptr;

	return pClient;
}

// The player the plugin set this roamer on (tsrp_roambots_targets, CHANGE 20), while he is alive.
edict_t* CBot::RoamTarget() const
{
	const int iSlot = ENTINDEX(m_pEdict);

	return (iSlot >= 1 && iSlot <= MAX_PLAYERS) ? RoamLivingClient(RoamNow().iTarget[iSlot]) : nullptr;
}

// The player the plugin sent this roamer to (tsrp_roambots_walkup, CHANGE 20), while he is alive.
edict_t* CBot::RoamWalkUp() const
{
	const int iSlot = ENTINDEX(m_pEdict);

	return (iSlot >= 1 && iSlot <= MAX_PLAYERS) ? RoamLivingClient(RoamNow().iWalkUp[iSlot]) : nullptr;
}

// The player this roamer follows (tsrp_roambots_follow, CHANGE 21), while he is alive.
edict_t* CBot::RoamLeader() const
{
	const int iSlot = ENTINDEX(m_pEdict);

	return (iSlot >= 1 && iSlot <= MAX_PLAYERS) ? RoamLivingClient(RoamNow().iFollow[iSlot]) : nullptr;
}

// Whether the player it is on its way to is the one it follows: it is set on nobody and on no errand (RoamSeek).
bool CBot::RoamFollows() const
{
	return m_pRoamSeeks != nullptr && m_pRoamSeeks == RoamLeader() && RoamTarget() == nullptr &&
		(RoamAttacker() != nullptr || RoamWalkUp() == nullptr);
}

// Whether a roamer can walk straight to a player: near, level, and nothing solid between.
bool CBot::RoamStraightTo(edict_t* pHim) const
{
	const Vector vHim = EntityOrigin(pHim);
	const Vector vTo = vHim - pev->origin;

	if (vTo.Length2D() >= ROAM_WALKUP_STRAIGHT || std::fabs(vTo.z) >= 64.0f)
		return false;

	TraceResult tr;
	TRACE_HULL(pev->origin, vHim, ignore_monsters, human_hull, m_pEdict, &tr);

	return !tr.fStartSolid && tr.flFraction >= 1.0f;
}

// Every frame with the player it follows (CHANGE 21): what it is at is dropped when it no longer fits where he is, and
// RoamLookForNewTasks finds the next. It keeps looking for enemies all the while. True while the way to him is a straight one.
bool CBot::RoamFollowOn(const Vector& vHim, const float fNow)
{
	CBotTask* pTask = m_Tasks.CurrentTask();
	const eBotTask iTask = pTask != nullptr ? pTask->Task() : BOT_TASK_NONE;
	const float fDistance = (vHim - pev->origin).Length2D();
	const bool bStands = iTask == BOT_TASK_WAIT_AND_FACE_VECTOR;

	if (!RoamStraightTo(m_pRoamSeeks))
	{
		if (bStands || iTask == BOT_TASK_MOVE_TO_VECTOR)
			RoamForgetWay();
		return false;
	}

	m_vRoamSeekFrom = vHim;

	if (fDistance <= (bStands ? ROAM_FOLLOW_AGAIN : ROAM_FOLLOW_NEAR))
	{
		if (pTask != nullptr && !bStands)
			RoamForgetWay();
		RoamProgressFrom(fNow);
	}
	else if (iTask == BOT_TASK_MOVE_TO_VECTOR)
	{
		pTask->SetVector(vHim);
		SetMoveVector(vHim);
	}
	else if (pTask != nullptr)
		RoamForgetWay();

	return true;
}

// A roamer on its way to one player (CHANGE 20): the one it is set on, until it sees and fights him, the one it was sent to, or the
// one it follows (CHANGE 21, RoamFollowOn). It
// drops what it was doing, takes the waypoints to him, and again when he has moved off; the last stretch to a player it was sent to
// goes straight at him, and beside him it stands and faces him. True while it goes straight or stands: this frame is settled then.
bool CBot::RoamSeek(const float fNow)
{
	edict_t* pTarget = RoamTarget();
	edict_t* pSeeks = pTarget;

	// in a fight it is on its way to nobody; with an attacker it goes on no errand
	if (m_pEnemy != nullptr)
		pSeeks = nullptr;
	else if (pSeeks == nullptr && RoamAttacker() == nullptr)
		pSeeks = RoamWalkUp();

	if (pSeeks == nullptr && m_pEnemy == nullptr)
		pSeeks = RoamLeader();

	if (pSeeks != m_pRoamSeeks)
	{
		m_pRoamSeeks = pSeeks;

		if (m_pEnemy == nullptr)
		{
			RoamForgetWay();
			RoamProgressFrom(fNow);

			// it turns to the player it was set on, and so sees him
			if (pTarget != nullptr)
				AddPriorityTask(CBotTask(BOT_TASK_FACE_EDICT, 0, pTarget, 0, 1.0f));
		}

		if (pSeeks != nullptr)
			m_vRoamSeekFrom = EntityOrigin(pSeeks);
	}

	if (pSeeks == nullptr)
		return false;

	const Vector vHim = EntityOrigin(pSeeks);

	if (RoamFollows())
	{
		if (RoamFollowOn(vHim, fNow))
			return false;
	}
	else if (pSeeks != pTarget)
	{
		const Vector vTo = vHim - pev->origin;
		const float fDistance = vTo.Length2D();

		if (fDistance < ROAM_WALKUP_STRAIGHT && std::fabs(vTo.z) < 64.0f)
		{
			TraceResult tr;
			TRACE_HULL(pev->origin, vHim, ignore_monsters, human_hull, m_pEdict, &tr);

			if (!tr.fStartSolid && tr.flFraction >= 1.0f)
			{
				const float fYaw = std::atan2(vTo.y, vTo.x) * (180.0f / 3.14159265f);

				pev->v_angle = Vector(0.0f, fYaw, 0.0f);
				pev->angles = pev->v_angle;
				pev->ideal_yaw = fYaw;
				pev->button = 0;

				StopMoving();
				m_fMoveSpeed = fDistance > ROAM_WALKUP_NEAR ? RoamNow().fWalk * ROAM_WALKUP_HURRY : 0.0f;
				m_fStrafeSpeed = 0.0f;

				if (m_fMoveSpeed > 0.0f)
					pev->button |= IN_FORWARD;

				if (!m_Tasks.NoTasksLeft())
					RoamForgetWay();

				RoamProgressFrom(fNow);
				return true;
			}
		}
	}

	if ((vHim - m_vRoamSeekFrom).Length() > ROAM_WALKUP_MOVED)
	{
		m_vRoamSeekFrom = vHim;
		RoamForgetWay();
	}

	return false;
}

// Whether a roamer is getting anywhere (GETTING ANYWHERE, above): ROAM_PROGRESS_DISTANCE from
// where it last got to. A pause, a wait or a fight counts as getting somewhere.
void CBot::RoamCheckProgress(const float fNow)
{
	const CBotTask* pTask = m_Tasks.CurrentTask();
	const bool bPausing = pTask != nullptr &&
		(pTask->Task() == BOT_TASK_WAIT_AND_FACE_VECTOR || pTask->Task() == BOT_TASK_WAIT);

	if (bPausing || m_pEnemy != nullptr || (pev->origin - m_vRoamProgressFrom).Length() >= ROAM_PROGRESS_DISTANCE)
	{
		RoamProgressFrom(fNow);
		return;
	}

	if (m_fRoamNextRegoal <= fNow)
	{
		m_fRoamNextRegoal = fNow + ROAM_REGOAL_AFTER;
		RoamGiveUpGoal();
	}

	if (m_fRoamNextUnstick <= fNow)
	{
		m_fRoamNextUnstick = fNow + ROAM_UNSTICK_AGAIN;

		char szUnstick[64];
		snprintf(szUnstick, sizeof(szUnstick), "tsrp_roambots_unstick %d\n", ENTINDEX(m_pEdict));
		SERVER_COMMAND(szUnstick);
	}
}

// Progress counted from here and now.
void CBot::RoamProgressFrom(const float fNow)
{
	m_vRoamProgressFrom = pev->origin;
	m_fRoamProgressTime = fNow;
	m_fRoamNextRegoal = fNow + ROAM_REGOAL_AFTER;
	m_fRoamNextUnstick = fNow + ROAM_UNSTICK_AFTER;
}

// Gives the walk it is on up: its goal is not picked again for ROAM_FAILED_GOAL_MEMORY, the
// waypoint it stood by is not where its next way starts, and the next think finds it a new goal.
void CBot::RoamGiveUpGoal()
{
	if (m_iWaypointGoalIndex != -1 && !m_FailedGoals.IsMember(m_iWaypointGoalIndex))
	{
		m_FailedGoals.Push(m_iWaypointGoalIndex);
		m_fNextClearFailedGoals = gpGlobals->time + ROAM_FAILED_GOAL_MEMORY;
	}

	m_iLastFailedWaypoint = m_iCurrentWaypointIndex;

	RoamForgetWay();
}

// Every task and the way it was walking, forgotten: the next think starts afresh from where it is.
void CBot::RoamForgetWay()
{
	m_Tasks.FlushTasks();
	m_CurrentTask = nullptr;
	m_stBotPaths.Destroy();

	m_iWaypointGoalIndex = -1;
	m_iCurrentWaypointIndex = -1;
	m_iPrevWaypointIndex = -1;
	m_iCurrentWaypointFlags = 0;
	m_fPrevWaypointDist = H9_WorldSpan(); // H9 (CHANGE 26): 4096 on GoldSrc, the map's width on Xash
	m_bMoveToIsValid = false;

	m_fStuckTime = 0.0f;
	m_fStrafeTime = 0.0f;
	m_fStrafeSpeed = 0.0f;

	m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;
}

// The player behind what hurt a roamer -- the entity itself, or the player who owns it (a grenade,
// a thrown blade) -- becomes its attacker, and a roamer not fighting yet turns to him. The world,
// itself or another bot: no one.
void CBot::RoamNoteAttacker(edict_t* pInflictor)
{
	if (pInflictor == nullptr || FNullEnt(pInflictor))
		return;

	edict_t* pAttacker = pInflictor;

	if (!(pAttacker->v.flags & FL_CLIENT))
		pAttacker = pInflictor->v.owner;

	if (pAttacker == nullptr || FNullEnt(pAttacker) || pAttacker == m_pEdict || !(pAttacker->v.flags & FL_CLIENT))
		return;

	// a hunter is hostile to no team, so a bot that shoots at it is its attacker as well (CHANGE 21)
	if ((pAttacker->v.flags & FL_FAKECLIENT) && !RoamHunts())
		return;

	// a faction roamer takes no one of its own side for an attacker (CHANGES 15 and 22)
	if (RoamFactionHostile() >= 0 && pev->team > 0 && RoamSide(pAttacker) == RoamSide(m_pEdict))
		return;

	if (pAttacker != m_pRoamAttacker && m_pEnemy == nullptr)
		AddPriorityTask(CBotTask(BOT_TASK_FACE_EDICT, 0, pAttacker, 0, 1.0f));

	m_pRoamAttacker = pAttacker;
	m_iRoamAttackerId = GETPLAYERUSERID(pAttacker);
	m_fRoamHurtTime = gpGlobals->time;
}

// The attacker of this life while he is still on the server; an edict a new player has taken
// since is someone else.
edict_t* CBot::RoamAttacker() const
{
	if (m_pRoamAttacker == nullptr || m_pRoamAttacker->free || !(m_pRoamAttacker->v.flags & FL_CLIENT) ||
		GETPLAYERUSERID(m_pRoamAttacker) != m_iRoamAttackerId)
		return nullptr;

	return m_pRoamAttacker;
}

// Whom a roamer fights: its attacker, and, while the citizens are insurgents, every player who is
// not a bot -- or only the players of tsrp_roambots_insurgent_team -- and, with the teams in use,
// every bot of another team as well (CHANGE 14). Never anything else, not even a door in its way.
bool CBot::RoamIsEnemy(edict_t* pEntity) const
{
	if (pEntity == nullptr || pEntity == m_pEdict || !(pEntity->v.flags & FL_CLIENT))
		return false;

	if (pEntity->v.takedamage == DAMAGE_NO || (pEntity->v.effects & EF_NODRAW) || !EntityIsAlive(pEntity))
		return false;

	// The player the plugin set it on and the players its team wants are its enemies whatever team they are on; a spared one is
	// nobody's (CHANGE 20).
	if (LawSpares(pEntity))
		return false;

	// A hunter has one player to see to: the others its team wants are the patrols' (CHANGE 21).
	if (pEntity == RoamTarget() || (!RoamHunts() && LawWants(pEntity, pev->team)))
		return true;

	// A faction roamer (CHANGE 15) never fights one of its own side (RoamSide, CHANGE 22), its attacker included; its enemies are its
	// attacker and the players and bots of the sides the plugin gives it, whatever the insurgency is. A client no team is set on yet is
	// nobody's enemy.
	const int iFactionHostile = RoamFactionHostile();

	if (iFactionHostile >= 0)
	{
		const int iHis = RoamSide(pEntity);

		if (iHis <= 0 || (pev->team > 0 && iHis == RoamSide(m_pEdict)))
			return false;

		if (pEntity == RoamAttacker())
			return true;

		return iHis <= 30 && (iFactionHostile & (1 << (iHis - 1))) != 0;
	}

	if (pEntity == RoamAttacker())
		return true;

	const RoamSettings& roam = RoamNow();

	if (!roam.bHostile)
		return false;

	// The teams are in use when the server gives the roamer a team in pev->team: tsrp_roambots puts every citizen on team 2 while an
	// insurgency lasts (3 otherwise), and Apollo RP's ARP_TS puts a player on the team of his job, 2 for an insurgent's. With none in use both read 0.
	// Then only a player is an enemy, as in CHANGE 8. With the teams in use the insurgent fights everyone who is on another team,
	// players and bots alike (the guards of the Middle Sea Republic are bots), and never one of its own team, whoever the roamer is
	// set on: a client no team is set on yet (a player ARP has not placed) is nobody's enemy until it is. Its attacker stays an
	// enemy: it is answered above, whatever team he is on.
	//
	// This is the insurgents' rule, and every roamer is a citizen so far. A roamer of another kind (a guard, on the Middle Sea
	// Republic's team, which fights the insurgents) takes its own rule here, ahead of this one, told by its team.
	if (pev->team > 0)
	{
		if (pEntity->v.team <= 0 || pEntity->v.team == pev->team)
			return false;
	}
	else if (pEntity->v.flags & FL_FAKECLIENT)
	{
		return false;
	}

	return roam.iHostileTeam <= 0 || pEntity->v.team == roam.iHostileTeam;
}

// Whether a roamer has a fight to look for: an attacker, players to hunt as an insurgent, or, for a
// faction roamer, a team it is hostile to (CHANGE 15).
bool CBot::RoamWantsFight() const
{
	if (RoamAttacker() != nullptr || MonstersAbout() || SoldierAttacker() != nullptr) // a soldier that hurt it (CHANGE 23)
		return true;

	// one player it is set on, or somebody its team wants (CHANGE 20)
	if (RoamTarget() != nullptr || (pev->team >= 1 && pev->team <= 30 && (RoamNow().iWantedTeams & (1 << (pev->team - 1))) != 0))
		return true;

	const int iFactionHostile = RoamFactionHostile();

	return iFactionHostile >= 0 ? iFactionHostile != 0 : RoamNow().bHostile;
}

// The teams a faction roamer is hostile to, bit (team - 1), from tsrp_roambots_factions; -1 for a citizen (CHANGE 15).
int CBot::RoamFactionHostile() const
{
	const RoamSettings& roam = RoamNow();
	const int iSlot = ENTINDEX(m_pEdict);

	return (iSlot >= 1 && iSlot <= MAX_PLAYERS) ? roam.iFactionHostile[iSlot] : -1;
}

// Whether a roamer is a hunter (CHANGE 21): a faction roamer that tsrp_roambots_factions makes hostile to no team, set on a player
// (tsrp_roambots_targets). It runs to him, fights him and whoever attacks it, and nobody else.
bool CBot::RoamHunts() const
{
	return RoamFactionHostile() == 0 && RoamTarget() != nullptr;
}

// Whether a roamer that fights nobody runs (CHANGE 21): a hunter, and one that is left behind by the player it follows.
bool CBot::RoamRuns() const
{
	return RoamHunts() || (RoamFollows() && (EntityOrigin(m_pRoamSeeks) - pev->origin).Length2D() > ROAM_FOLLOW_RUN);
}

// The towns a faction roamer keeps to, bits of tsrp_roambots_town_boxes; 0 for anywhere, and for a citizen (CHANGE 15).
int CBot::RoamFactionTowns() const
{
	const RoamSettings& roam = RoamNow();
	const int iSlot = ENTINDEX(m_pEdict);

	return (iSlot >= 1 && iSlot <= MAX_PLAYERS && roam.iFactionHostile[iSlot] >= 0) ? roam.iFactionTowns[iSlot] : 0;
}

// Whether a roamer fights with its weapons: a faction roamer always, a citizen as an insurgent; any other
// citizen fights its attacker with its hands.
bool CBot::RoamFightsArmed() const
{
	return RoamFactionHostile() >= 0 || RoamNow().bHostile ||
		(EntityIsHostileMonster(m_pEnemy) && !RoamHoldsMelee()) || // a citizen with a gun in hand uses it on a monster (CHANGE 16)
		(EntityIsSoldier(m_pEnemy) && !RoamHoldsMelee());          // and on a soldier (CHANGE 23)
}

// Whether a roamer holds a hand weapon: its fists (kung fu, 36 here), a knife or the katana. What
// it holds is not known until TS has told: then it is taken for its hands.
bool CBot::RoamHoldsMelee() const
{
	if (m_pCurrentWeapon == nullptr)
		return true;

	const int iId = m_pCurrentWeapon->GetID();

	return iId == 36 || iId == 25 || iId == 34 || iId == 35;
}

// MECH WEAPONS (CHANGE 13)
//
// A Mech carries two weapons, the M60 (weapon 32) and the rocket launcher (weapon 41, H9's own: reTS ts_mechrocket.cpp). Stock rcbot
// chooses no weapon in a TS fight: it presses attack with whatever the game put in hand. A bot that holds both alternates now. What it
// knows of its arsenal comes from the game's own messages (WStatus, WeaponInfo and ResetHUD, bot_client.cpp; bot_mech.h, mech::State),
// so it does not depend on any plugin, and mech::decide is the rule that picks the weapon:
//   - Looking (MechThink, ten times a second): the target, how far its aim point is, whether a rocket flies the line to it, how many
//     enemies a blast on it would take. The answer is a weapon, asked for with the game's own select command ("weapon_32",
//     "weapon_41") at most once every cmdGap seconds, and once every dwell (3 s and up to half as much again, a different one each
//     time) unless the situation forces it.
//   - The M60 is the default. The launcher comes out for a target that is far enough, in clear sight of a rocket, and has held so
//     for half a second, or for one of a group (a group is let in nearer); it fires its salvo; the M60 takes over again while a
//     target is in sight. The M60 is also for a near target, for a target a rocket is no use against (a door), and whenever the
//     launcher is empty, spent or refused. A switch is never made while a salvo is leaving. The game reloads a dry launcher only
//     while it is in hand and a switch throws the reload away, so an emptied launcher is reloaded in the quiet (no target for
//     two seconds) and put away loaded; it is waited on in hand only when the target is too far for the M60 to matter.
//   - Shooting (MechFire): with the launcher in hand the stock press is not used. The launcher is pulled once, when it is out,
//     loaded, ready and aimed: the line ahead of the bot meets the target's feet, no wall is in front of the bot, no teammate is in
//     the line, and none is near the blast when friendly fire is on. Then it is left alone for h9_mechrocket_rate and the salvo
//     (h9_mechrocket_salvo rockets, h9_mechrocket_stagger apart). The trigger is never held. A pull whose rocket never appears is
//     counted, and two in a row leave the launcher alone for a while.
//   - Aiming (GetAimVector, MechRocketAim): at the target's feet when he stands on the floor, led by the rocket's flight time.
//   - Not a Mech (the bot lacks one of the two), a roaming citizen, tsm_bot_mech_rocket 0, h9_mechrocket 0: nothing here runs.
// The debug aid is the server console command "rcbot debug mech 1" (0 puts it off): every look that changes the answer, every switch
// and every pull go to the server log with the reason. Without it the first MECH_LOG_FIRST lines of a map are logged anyway.

bool CBot::MechPlay() const
{
	return gBotGlobals.IsMod(MOD_TS) && m_Mech.isMech() && !IsRoamer() && MechNow().bOn && MechNow().bLauncher && !StratOn();
}

// INFANTRY ROCKETS (CHANGE 38)
//
// On Strategy's maps a bot on foot with the rocket launcher (the light one with its three rockets, a Heavy's from the start, or the four
// rocket one of the kit) uses it against the other side's vehicles and buildings, never against men, and its other gun for the rest. The
// rule is the Mech's above, MechThink and MechFire, with mech::infantry's numbers; FindEnemy puts a vehicle in sight before men farther
// than 350 units while the launcher is loaded. It is aimed at the middle of the box, led by the rocket's flight; it is not fired through
// haze or a vehicle's smoke, with anybody of its own side in the line or, friendly fire or not, a player or a soldier of its side within
// the blast (CHANGE 49), at less than 320 units or more than 2400, nor at what is too fast to be hit. rcbot_st_rockets 0 puts it off; st_antiveh gives bots the launcher only where that is 1.
bool CBot::RocketMan() const
{
	return m_Mech.ownRl && gBotGlobals.IsMod(MOD_TS) && StratOn() && !IsRoamer() && CVAR_GET_FLOAT("rcbot_st_rockets") > 0.0f;
}

bool CBot::RocketReady() const
{
	return RocketMan() && m_Mech.clipRl != 0 && m_Mech.refusedUntil <= gpGlobals->time;
}

// A player or a sentry turret is a target for a rocket, a door or a window is not.
bool CBot::MechFit(const edict_t* pEnemy) const
{
	if (pEnemy == nullptr || FNullEnt(pEnemy))
		return false;

	if (RocketMan())
	{
		if (StratIsVehicle(pEnemy))
			return StratVehicleIsEnemy(pEnemy, pev->team);

		if (std::strcmp(STRING(pEnemy->v.classname), "st_building") == 0)
			return StratBuildingIsEnemy(pEnemy, pev->team, true);

		return std::strcmp(STRING(pEnemy->v.classname), "turret") == 0;
	}

	if (pEnemy->v.flags & FL_CLIENT)
		return true;

	return std::strcmp(STRING(pEnemy->v.classname), "turret") == 0;
}

bool CBot::MechAimsRocket(const edict_t* pEnemy) const
{
	return m_Mech.wielded == mech::WPN_LAUNCHER && MechFit(pEnemy) && LauncherPlay();
}

// Where to aim a rocket at a target whose middle is vCenter: where he will be when it gets there, at his feet if he stands on the
// floor and the line to them is open.
Vector CBot::MechRocketAim(const edict_t* pEnemy, const Vector& vCenter) const
{
	const MechSettings& cfg = MechNow();
	const Vector vGun = GetGunPosition();
	const float fLead = mech::leadTime((vCenter - vGun).Length(), cfg.fSpeed, MECH_LEAD_CAP);

	TraceResult tr;

	// his walk along the floor for as long as the rocket flies; a wall on the way stops the lead there
	Vector vWalk = pEnemy->v.velocity;
	vWalk.z = 0.0f;

	Vector vAim = vCenter + vWalk * fLead;

	if (vWalk.Length() > 1.0f)
	{
		UTIL_TraceLine(vCenter, vAim, ignore_monsters, m_pEdict, &tr);

		if (tr.flFraction < 1.0f)
			vAim = vCenter + (vAim - vCenter) * std::max(0.0f, tr.flFraction - 0.05f);
	}

	if ((pEnemy->v.flags & FL_ONGROUND) && !RocketMan())
	{
		const Vector vFeet(vAim.x, vAim.y, vAim.z - pEnemy->v.size.z * 0.5f + MECH_FOOT_RISE);

		UTIL_TraceLine(vGun, vFeet, ignore_monsters, m_pEdict, &tr);

		if (tr.flFraction >= 0.97f)
			vAim = vFeet;
	}

	return vAim;
}

// Whether a rocket flies from the gun to the aim point: nothing but the target (or another enemy) in the way, and no wall near the bot.
bool CBot::MechPathClear(const Vector& vAim, const edict_t* pTarget)
{
	const Vector vGun = GetGunPosition();
	TraceResult tr;

	// infantry: not into what a player could not see (CHANGE 38)
	if (RocketMan())
	{
		const float fSight = HazeSight();

		if ((fSight > 0.0f && (vAim - vGun).Length() > fSight) || SmokeBetween(vGun, vAim) ||
			!mech::hittable((vAim - vGun).Length(), pTarget->v.velocity.Length(), MechNow().fSpeed))
			return false;
	}

	UTIL_TraceLine(vGun, vAim, dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

	if (tr.flFraction >= 1.0f)
		return true;

	edict_t* pHit = tr.pHit;

	if (pHit != nullptr && !FNullEnt(pHit))
	{
		if (pHit == pTarget)
			return true;

		// another enemy in the line takes the rocket as well; a teammate, a door or a window does not
		return MechFit(pHit) && IsEnemy(pHit);
	}

	// the world: the floor under the aim point is no wall
	return (tr.vecEndPos - vAim).Length() <= MECH_FLOOR_SLACK && (tr.vecEndPos - vGun).Length() >= MECH_WALL_NEAR;
}

// Whether a rocket fired now, along the bot's view, bursts where it should: near the aim point, not in a wall in front of the bot, with
// no teammate in the line and none near the blast when friendly fire is on.
bool CBot::MechAimedAt(const Vector& vAim, const edict_t* pTarget)
{
	const MechSettings& cfg = MechNow();
	const Vector vGun = GetGunPosition();
	const float fDist = (vAim - vGun).Length();

	UTIL_MakeVectors(pev->v_angle);

	const Vector vEnd = vGun + gpGlobals->v_forward * (fDist + 128.0f);
	TraceResult tr;

	UTIL_TraceLine(vGun, vEnd, dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

	const Vector vImpact = tr.vecEndPos;
	edict_t* pHit = tr.pHit;
	const bool bSomeone = pHit != nullptr && !FNullEnt(pHit);

	// on the target: it is in the line, or the line ends close to the aim point
	if (!(bSomeone && pHit == pTarget) && (vImpact - vAim).Length() > mech::aimTolerance(cfg.fRadius))
		return false;

	// a teammate (or the other side's sentry's own side) in the line
	if (bSomeone && pHit != pTarget && (MechFit(pHit) || (RocketMan() && pHit->v.takedamage != DAMAGE_NO)) && !IsEnemy(pHit))
		return false;

	// and the blast must not reach the bot when the game lets it hurt him, nor a wall right in front of him
	if ((vImpact - vGun).Length() < (cfg.bSelfDamage ? cfg.fRadius * 1.4f : MECH_WALL_NEAR))
		return false;

	// infantry: never with its own people there, the AI soldiers among them, as the tanks and the artillery (CHANGE 49)
	if (RocketMan())
		return !RocketFriendsNear(vImpact, cfg.fRadius);

	return !(cfg.bFriendlyFire && MechAlliesNear(vImpact, cfg.fRadius));
}

// Whether a player or an AI soldier of the bot's side is alive within a blast of this point.
bool CBot::RocketFriendsNear(const Vector& vPoint, const float fRadius) const
{
	edict_t* pEnt = nullptr;

	while ((pEnt = UTIL_FindEntityInSphere(pEnt, vPoint, fRadius * 1.1f)) != nullptr)
	{
		if (pEnt == m_pEdict || (!(pEnt->v.flags & FL_CLIENT) && !EntityIsSoldier(pEnt)))
			continue;

		if (pEnt->v.team == pev->team && EntityIsAlive(pEnt))
			return true;
	}

	return false;
}

// Whether a teammate is alive within a blast of this point.
bool CBot::MechAlliesNear(const Vector& vPoint, const float fRadius)
{
	const int iLast = std::min(static_cast<int>(gpGlobals->maxClients), static_cast<int>(MAX_PLAYERS));

	for (int i = 1; i <= iLast; i++)
	{
		edict_t* pPlayer = INDEXENT(i);

		if (pPlayer == nullptr || pPlayer->free || pPlayer == m_pEdict || !(pPlayer->v.flags & FL_CLIENT))
			continue;

		if (!EntityIsAlive(pPlayer) || IsEnemy(pPlayer))
			continue;

		if ((EntityOrigin(pPlayer) - vPoint).Length() < fRadius * 1.1f)
			return true;
	}

	return false;
}

// How many enemies a blast on the target would take: the target and the enemies within a blast of him.
int CBot::MechGroupAt(const edict_t* pTarget, const float fRadius)
{
	const int iLast = std::min(static_cast<int>(gpGlobals->maxClients), static_cast<int>(MAX_PLAYERS));
	const Vector vTarget = EntityOrigin(pTarget);
	int iCount = 1;

	for (int i = 1; i <= iLast; i++)
	{
		edict_t* pPlayer = INDEXENT(i);

		if (pPlayer == nullptr || pPlayer->free || pPlayer == m_pEdict || pPlayer == pTarget || !(pPlayer->v.flags & FL_CLIENT))
			continue;

		if (!EntityIsAlive(pPlayer) || !IsEnemy(pPlayer))
			continue;

		if ((EntityOrigin(pPlayer) - vTarget).Length() < fRadius)
			iCount++;
	}

	return iCount;
}

// Whether a rocket of this bot's is in flight: the game names the entity h9_mechrocket and makes the shooter its owner.
bool CBot::MechRocketInFlight() const
{
	edict_t* pRocket = nullptr;

	for (int i = 0; i < MECH_ROCKET_SCAN; i++)
	{
		pRocket = UTIL_FindEntityByClassname(pRocket, "h9_mechrocket");

		if (pRocket == nullptr)
			break;

		if (pRocket->v.owner == m_pEdict)
			return true;
	}

	return false;
}

void CBot::MechLog(const char* fmt, ...) const
{
	// The first lines of a map are logged unasked, so that a run can be checked without a console; the debug level (rcbot debug mech 1)
	// logs them all. The clock starts again at each map.
	static int s_iLogged = 0;
	static float s_fLastLog = 0.0f;

	if (gpGlobals->time < s_fLastLog)
		s_iLogged = 0;

	s_fLastLog = gpGlobals->time;

	if (!gBotGlobals.IsDebugLevelOn(BOT_DEBUG_MECH_LEVEL))
	{
		if (s_iLogged >= MECH_LOG_FIRST)
			return;

		s_iLogged++;
	}

	char szText[256];
	va_list argptr;

	va_start(argptr, fmt);
	vsnprintf(szText, sizeof(szText), fmt, argptr);
	va_end(argptr);

	UTIL_LogPrintf("[RCBOT MECH] %s: %s\n", pev != nullptr ? STRING(pev->netname) : "?", szText);
}

// Asks the game for a weapon with its own select command and waits for its WeaponInfo to say it is in hand. The dwell before the next
// choice is drawn here; after a switch the situation forced it is longer, so that a target at the edge of the range does not send the
// bot back and forth.
void CBot::MechSelect(const int iType, const bool bForced)
{
	const MechSettings& cfg = MechNow();
	const float fNow = gpGlobals->time;

	FakeClientCommand(m_pEdict, "weapon_%d", iType);

	m_Mech.pending = iType;
	m_Mech.pendingAt = fNow;
	m_Mech.lastSwitch = fNow;
	m_Mech.dwell = cfg.tune.dwell * (1.0f + RANDOM_FLOAT(0.0f, cfg.tune.dwellJitter)) * (bForced ? cfg.tune.forcedDwell : 1.0f);
}

// A Mech bot's look at its fight, ten times a second, while it is alive: which weapon should be in its hand.
void CBot::MechThink()
{
	const bool bRocketMan = RocketMan();

	if (!bRocketMan && !MechPlay())
	{
		if (StratOn())
			return;

		// tsm_bot_mech_rocket was turned off with the launcher out: the M60 is what a stock bot has in hand, so the bot goes back to it
		if (m_Mech.wielded == mech::WPN_LAUNCHER && m_Mech.own60 && m_Mech.pending == 0 && gBotGlobals.IsMod(MOD_TS) && !IsRoamer() &&
			!MechNow().bOn && gpGlobals->time - m_Mech.lastSwitch >= MechNow().tune.cmdGap)
			MechSelect(mech::WPN_M60, true);

		return;
	}

	MechSettings cfg = MechNow();
	const float fNow = gpGlobals->time;
	const int iGun = bRocketMan ? m_Mech.gunBeside() : mech::WPN_M60;

	if (bRocketMan)
		cfg.tune = mech::infantry(cfg.tune, MechCvar("st_rocket_light_reload", 8.0f), mech::salvoTime(cfg.iSalvo, cfg.fStagger));

	m_Mech.fixClocks(fNow);

	// the first sign, for whoever checks that the game's messages reach the bot
	if (!m_Mech.announced)
	{
		m_Mech.announced = true;
		MechLog("carries %s and the launcher (in hand %d, its gun %d, launcher %d/%d)", bRocketMan ? "a gun" : "the M60", m_Mech.wielded, iGun,
			m_Mech.clipRl, m_Mech.reserveRl);
	}

	// A select command that the game never answered with a WeaponInfo was refused: the weapon is not the bot's, or cannot be wielded
	// now. The launcher is left alone for a while; an M60 that cannot be selected is none the bot has.
	if (m_Mech.pending != 0 && fNow - m_Mech.pendingAt > cfg.tune.switchWait)
	{
		MechLog("weapon_%d got no answer in %.1f s: refused", m_Mech.pending, cfg.tune.switchWait);

		if (m_Mech.pending == mech::WPN_LAUNCHER)
			m_Mech.refusedUntil = fNow + cfg.tune.refusal;
		else if (bRocketMan)
			m_Mech.onWStatus(m_Mech.pending, 0, 0);
		else
			m_Mech.own60 = false;

		m_Mech.pending = 0;
		return;
	}

	// The rocket of the last pull: found, or never launched. Two pulls in a row that launch nothing mean the launcher is not ready or
	// not wanted, whatever the clip says.
	if (m_Mech.watching && fNow - m_Mech.lastPull >= MECH_WATCH_FROM)
	{
		if (MechRocketInFlight())
		{
			m_Mech.watching = false;
			m_Mech.dud = 0;
		}
		else if (fNow - m_Mech.lastPull > MECH_WATCH_UNTIL)
		{
			m_Mech.watching = false;
			m_Mech.dud++;
			m_Mech.clipRl = 0;
			MechLog("the pull launched no rocket (%d in a row)", m_Mech.dud);

			if (m_Mech.dud >= 2)
			{
				m_Mech.dud = 0;
				m_Mech.refusedUntil = fNow + cfg.tune.refusal;
				MechLog("the launcher is left alone for %.0f s", cfg.tune.refusal);
			}
		}
	}

	// The game reloads an empty launcher in hand, and a resupply fills a spent one, without a word to the bot.
	m_Mech.ageClip(fNow, cfg.tune.reloadAssume, cfg.tune.spentRecheck);

	const float fOut = std::max(m_Mech.lastPull, m_Mech.wieldedAt);

	if (fNow < m_Mech.nextLook)
		return;

	m_Mech.nextLook = fNow + MECH_LOOK_EVERY;

	mech::Look look;

	// infantry's gun, whichever it is, stands in the M60's place in the rule; another weapon in hand is changed for it
	look.own60 = bRocketMan ? iGun != 0 : m_Mech.own60;
	look.ownRl = m_Mech.ownRl;
	look.wielded = bRocketMan && m_Mech.wielded >= 0 && m_Mech.wielded == iGun ? mech::WPN_M60 : m_Mech.wielded;
	look.clipRl = m_Mech.clipRl;
	look.reserveRl = m_Mech.reserveRl;
	look.refused = m_Mech.refusedUntil > fNow;
	look.pending = m_Mech.pending != 0;
	look.sinceSwitch = fNow - m_Mech.lastSwitch;
	look.dwell = m_Mech.dwell;
	look.sincePull = fNow - m_Mech.lastPull;
	look.sinceOut = fNow - fOut;
	look.afterPull = m_Mech.lastPull >= m_Mech.wieldedAt;
	look.salvoTime = mech::salvoTime(cfg.iSalvo, cfg.fStagger);

	edict_t* pEnemy = m_pEnemy;

	if (pEnemy != nullptr && !FNullEnt(pEnemy) && !pEnemy->free && HasCondition(BOT_CONDITION_SEE_ENEMY) && EntityIsAlive(pEnemy))
	{
		m_Mech.seenTarget = fNow;

		look.target = true;
		look.fit = MechFit(pEnemy);

		const Vector vAim = MechRocketAim(pEnemy, EntityOrigin(pEnemy));

		look.dist = (vAim - GetGunPosition()).Length();

		if (look.fit)
		{
			look.clear = MechPathClear(vAim, pEnemy);

			// a group is counted for a target that is far enough for the count to matter
			if (look.dist >= cfg.tune.floorFire && fNow - m_Mech.groupAt >= MECH_GROUP_EVERY)
			{
				m_Mech.group = MechGroupAt(pEnemy, cfg.fRadius);
				m_Mech.groupAt = fNow;
			}

			look.group = m_Mech.group;
		}

		look.need = mech::fireRange(cfg.tune, cfg.fRadius, cfg.bSelfDamage, look.group >= 2);
	}

	// how long the target has been one for the launcher to come out for
	if (mech::farEnough(cfg.tune, look))
	{
		if (m_Mech.farSince == mech::LONG_AGO)
			m_Mech.farSince = fNow;

		look.farFor = fNow - m_Mech.farSince;
	}
	else
	{
		m_Mech.farSince = mech::LONG_AGO;
	}

	look.sinceTarget = fNow - m_Mech.seenTarget;

	const mech::Decision dec = mech::decide(cfg.tune, look);

	if (dec.pick != mech::KEEP)
	{
		MechLog("%s -> %s: %s (target %s, %.0f units, line %s, group %d, launcher %d/%d)",
			m_Mech.wielded == mech::WPN_LAUNCHER ? "launcher" : (m_Mech.wielded == mech::WPN_M60 ? "m60" : "other"),
			dec.pick == mech::TO_LAUNCHER ? "launcher" : "m60", mech::whyName(dec.why), look.target ? (look.fit ? "yes" : "unfit") : "none",
			look.dist, look.clear ? "clear" : "blocked", look.group, m_Mech.clipRl, m_Mech.reserveRl);
	}
	else if ((dec.why != m_Mech.lastWhy || dec.pick != m_Mech.lastPick) && gBotGlobals.IsDebugLevelOn(BOT_DEBUG_MECH_LEVEL))
	{
		MechLog("keeps the %s: %s (target %s, %.0f units, line %s, group %d, launcher %d/%d)",
			m_Mech.wielded == mech::WPN_LAUNCHER ? "launcher" : (m_Mech.wielded == mech::WPN_M60 ? "m60" : "other"),
			mech::whyName(dec.why), look.target ? (look.fit ? "yes" : "unfit") : "none", look.dist, look.clear ? "clear" : "blocked",
			look.group, m_Mech.clipRl, m_Mech.reserveRl);
	}

	m_Mech.lastWhy = static_cast<int>(dec.why);
	m_Mech.lastPick = static_cast<int>(dec.pick);

	if (dec.pick != mech::KEEP && fNow - m_Mech.lastSwitch >= cfg.tune.cmdGap)
		MechSelect(dec.pick == mech::TO_LAUNCHER ? mech::WPN_LAUNCHER : iGun, dec.forced);
}

// The trigger of a Mech with the launcher in hand. True: it is the Mech code's this frame (pressed or deliberately left alone), and the
// stock press is skipped. False: the M60 or anything else is in hand, or the bot is no Mech, and the stock press stands.
bool CBot::MechFire()
{
	if (m_Mech.wielded != mech::WPN_LAUNCHER || !LauncherPlay())
		return false;

	MechSettings cfg = MechNow();

	if (RocketMan())
		cfg.tune = mech::infantry(cfg.tune, MechCvar("st_rocket_light_reload", 8.0f), mech::salvoTime(cfg.iSalvo, cfg.fStagger));

	const float fNow = gpGlobals->time;
	edict_t* pEnemy = m_pEnemy;

	// not while a switch is on its way, nor at a target a rocket is no use against
	if (m_Mech.pending != 0 || pEnemy == nullptr || FNullEnt(pEnemy) || pEnemy->free || !MechFit(pEnemy))
		return true;

	// infantry waits out the reload behind something (CHANGE 38)
	if (m_Mech.clipRl == 0 && RocketMan())
		RunForCover(EntityOrigin(pEnemy));

	// the launcher's own delay, its draw, a refusal, an empty clip
	if (!m_Mech.mayPull(fNow, cfg.tune.deploy))
		return true;

	const Vector vAim = MechRocketAim(pEnemy, EntityOrigin(pEnemy));
	const float fDist = (vAim - GetGunPosition()).Length();

	if (fDist < mech::fireRange(cfg.tune, cfg.fRadius, cfg.bSelfDamage, m_Mech.group >= 2) || fDist > cfg.tune.maxFire)
		return true;

	if (!MechAimedAt(vAim, pEnemy))
		return true;

	// one press: the salvo leaves by itself, and the button is not held (it is not pressed at all while the bot reloads)
	if (pev->button & IN_RELOAD)
		return true;

	pev->button |= IN_ATTACK;

	const int iClipWas = m_Mech.clipRl;

	m_Mech.onPull(fNow, cfg.iSalvo, cfg.iClip, mech::pullCooldown(cfg.fRate, cfg.iSalvo, cfg.fStagger));

	MechLog("pulls the launcher at %s, %.0f units (clip %d, spare %d, salvo %d, next pull in %.1f s)", STRING(pEnemy->v.classname), fDist, iClipWas,
		m_Mech.reserveRl, cfg.iSalvo, m_Mech.nextPull - fNow);

	return true;
}

// FRAGS (CHANGE 39)
//
// On Strategy's maps a bot throws the M61 of its kit with the game's own quick throw ("ms_ability grenade", a player's key J: the gun stays in
// its hands), at men in a group or at one who has just gone behind something, 300 to 900 units off (frag::decide). The place is where the bot sees
// the enemy or saw him last; it never knows more. It throws with nobody of its side within 350 units of the place (800 where friendly fire is
// on), at men who stand or walk. It works out the whole way of the grenade, its own running and the hops on the floor included, and takes the throw
// that goes off nearest to the place, within 120 units and with nothing between it and the men there; because the blast reaches far, only where a
// wall stands between it and the bot or from 550 units on. Then it runs from the place while the fuse burns. It throws less exactly the less its aim
// skill is. Two bots of a side do not throw at the same place within four seconds. rcbot_st_frags 0 puts it off.
namespace
{
	constexpr float FRAG_LOOK_EVERY = 0.2f;
	constexpr int FRAG_SIDE_THROWS = 8;           // the last throws of each side
	constexpr float FRAG_AIM_ERROR = 5.0f;        // degrees at no aim skill at all

	struct FragThrow
	{
		float fTime = frag::LONG_AGO;
		Vector vPlace = Vector(0, 0, 0);
	};

	FragThrow g_FragThrows[objplan::SIDES_MOST + 1][FRAG_SIDE_THROWS];
	int g_iFragNext[objplan::SIDES_MOST + 1] = {};

	// Counted for the log since the map began.
	struct FragCount
	{
		int nGroup = 0;
		int nCover = 0;
		int nNoArc = 0;
		int nBurst = 0;
		float fOff = 0.0f;       // how far from its place each went off, summed
		int nFoes = 0;           // enemies caught, men of its own, and bursts that caught no enemy
		int nOwn = 0;
		int nEmpty = 0;
		float fNextLog = 0.0f;
		int nLogged = 0;
	};

	FragCount g_Frag;

	void FragLog(const float fNow)
	{
		if (g_Frag.fNextLog > fNow + 61.0f)
			g_Frag = FragCount();

		if (fNow < g_Frag.fNextLog)
			return;

		g_Frag.fNextLog = fNow + 60.0f;

		const int nAll = g_Frag.nGroup + g_Frag.nCover + g_Frag.nNoArc;

		if (nAll == g_Frag.nLogged)
			return;

		g_Frag.nLogged = nAll;
		UTIL_LogPrintf("[RCBOT FRAG] thrown %d at groups, %d behind cover; %d times no throw came near; %d burst, %.0f units from the place on average, %d enemies and %d of their own within 300, %d of them near no enemy\n",
			g_Frag.nGroup, g_Frag.nCover, g_Frag.nNoArc, g_Frag.nBurst, g_Frag.nBurst > 0 ? g_Frag.fOff / static_cast<float>(g_Frag.nBurst) : 0.0f,
			g_Frag.nFoes, g_Frag.nOwn, g_Frag.nEmpty);
	}
}

bool CBot::FragMan() const
{
	return m_Mech.owns(frag::WPN) && gBotGlobals.IsMod(MOD_TS) && StratOn() && !IsRoamer() && CVAR_GET_FLOAT("rcbot_st_frags") > 0.0f;
}

// Whether somebody of the bot's side, a player or a soldier, is too near to a place for a blast there.
bool CBot::FragFriendsNear(const Vector& vPlace) const
{
	const float fReach = MechNow().bFriendlyFire ? frag::FRIENDS_FF : frag::FRIENDS;
	edict_t* pEnt = nullptr;

	while ((pEnt = UTIL_FindEntityInSphere(pEnt, vPlace, fReach)) != nullptr)
	{
		if (pEnt == m_pEdict || (!(pEnt->v.flags & FL_CLIENT) && !EntityIsSoldier(pEnt)))
			continue;

		if (pEnt->v.team == pev->team && EntityIsAlive(pEnt))
			return true;
	}

	return false;
}

// The enemies in sight of the bot near a place.
int CBot::FragGroupAt(const Vector& vPlace)
{
	edict_t* pEnt = nullptr;
	int iCount = 0;

	while ((pEnt = UTIL_FindEntityInSphere(pEnt, vPlace, frag::GROUP_IN)) != nullptr)
	{
		if (!(pEnt->v.flags & FL_CLIENT) && !EntityIsSoldier(pEnt))
			continue;

		if (EntityIsAlive(pEnt) && IsEnemy(pEnt) && !InHaze(pEnt) && FVisible(pEnt))
			iCount++;
	}

	return iCount;
}

// Whom a blast at a place would hurt out to frag's full 300 units: the living of the other side, and of the bot's own.
void CBot::FragCaught(const Vector& vBurst, int& iFoes, int& iOwn) const
{
	edict_t* pEnt = nullptr;

	iFoes = iOwn = 0;

	while ((pEnt = UTIL_FindEntityInSphere(pEnt, vBurst, 300.0f)) != nullptr)
	{
		if ((!(pEnt->v.flags & FL_CLIENT) && !EntityIsSoldier(pEnt)) || !EntityIsAlive(pEnt) || !objplan::isSide(pEnt->v.team))
			continue;

		TraceResult tr;

		UTIL_TraceLine(vBurst + Vector(0.0f, 0.0f, 8.0f), EntityOrigin(pEnt), ignore_monsters, m_pEdict, &tr);

		if (tr.flFraction >= 0.98f)
			(pEnt->v.team == pev->team ? iOwn : iFoes)++;
	}
}

// The grenade in flight followed for the log: how far from its place it went off.
void CBot::FragWatch()
{
	if (m_Frag.watchTo <= 0.0f)
		return;

	edict_t* pGren = nullptr;

	if (m_Frag.grenade != 0)
	{
		pGren = INDEXENT(m_Frag.grenade);

		if (pGren == nullptr || pGren->free || std::strcmp(STRING(pGren->v.classname), "grenade") != 0 || pGren->v.owner != m_pEdict)
		{
			const Vector vOff = Vector(m_Frag.last[0] - m_Frag.aimedAt[0], m_Frag.last[1] - m_Frag.aimedAt[1], m_Frag.last[2] - m_Frag.aimedAt[2]);

			int iFoes = 0, iOwn = 0;

			FragCaught(Vector(m_Frag.last[0], m_Frag.last[1], m_Frag.last[2]), iFoes, iOwn);
			g_Frag.nBurst++;
			g_Frag.fOff += vOff.Length();
			g_Frag.nFoes += iFoes;
			g_Frag.nOwn += iOwn;
			g_Frag.nEmpty += iFoes == 0;
			MechLog("its frag burst %.0f units from the place, %d enemies and %d of its own in the open within 300", vOff.Length(), iFoes, iOwn);
			m_Frag.watchTo = 0.0f;
			m_Frag.grenade = 0;
			return;
		}
	}
	else
	{
		while ((pGren = UTIL_FindEntityByClassname(pGren, "grenade")) != nullptr)
		{
			if (pGren->v.owner == m_pEdict)
				break;
		}

		if (pGren == nullptr)
		{
			if (gpGlobals->time > m_Frag.watchTo)
				m_Frag.watchTo = 0.0f;

			return;
		}

		m_Frag.grenade = ENTINDEX(pGren);
	}

	m_Frag.last[0] = pGren->v.origin.x;
	m_Frag.last[1] = pGren->v.origin.y;
	m_Frag.last[2] = pGren->v.origin.z;
}

// Five times a second, while it is alive and on foot.
void CBot::FragThink()
{
	const float fNow = gpGlobals->time;

	m_Frag.fixClocks(fNow);

	if (fNow < m_Frag.nextLook)
		return;

	m_Frag.nextLook = fNow + FRAG_LOOK_EVERY;
	FragWatch();

	if (!FragMan())
		return;

	FragLog(fNow);

	// whom it fights: a man or a soldier, in sight now or a moment ago
	edict_t* pEnemy = m_pEnemy;
	const bool bSeen = pEnemy != nullptr && !FNullEnt(pEnemy) && !pEnemy->free && HasCondition(BOT_CONDITION_SEE_ENEMY) && EntityIsAlive(pEnemy) &&
		((pEnemy->v.flags & FL_CLIENT) || EntityIsSoldier(pEnemy));

	if (bSeen)
	{
		const Vector vAt = EntityOrigin(pEnemy);

		// how fast he goes, over the last few looks: a soldier's own velocity says nothing
		if (m_Frag.seenSince == frag::LONG_AGO || m_Frag.target != ENTINDEX(pEnemy))
		{
			m_Frag.seenSince = fNow;
			m_Frag.speed = 0.0f;
		}
		else if (fNow > m_Frag.seenAt)
		{
			const float fWent = Vector(vAt.x - m_Frag.at[0], vAt.y - m_Frag.at[1], 0.0f).Length() / (fNow - m_Frag.seenAt);

			m_Frag.speed += (fWent - m_Frag.speed) * 0.5f;
		}

		m_Frag.seenAt = fNow;
		m_Frag.at[0] = vAt.x;
		m_Frag.at[1] = vAt.y;
		m_Frag.at[2] = vAt.z;
		m_Frag.target = ENTINDEX(pEnemy);
		m_Frag.serial = pEnemy->serialnumber;
	}
	else
	{
		m_Frag.seenSince = frag::LONG_AGO;

		if (m_Frag.target == 0)
			return;

		// it fell in front of the bot: no throw at a dead man
		pEnemy = INDEXENT(m_Frag.target);

		if (fNow - m_Frag.seenAt > 4.5f || pEnemy == nullptr || pEnemy->free || pEnemy->serialnumber != m_Frag.serial || !EntityIsAlive(pEnemy))
		{
			m_Frag.target = 0;
			return;
		}
	}

	const int iSide = pev->team;

	if (!objplan::isSide(iSide))
		return;

	const Vector vPlace(m_Frag.at[0], m_Frag.at[1], m_Frag.at[2] - 30.0f);   // the floor under him
	const Vector vGun = GetGunPosition();
	frag::Look look;
	TraceResult tr;

	look.own = true;
	look.dist = (vPlace - pev->origin).Length2D();

	if (look.dist < frag::NEAR_MOST || look.dist > frag::FAR_MOST)
		return;

	look.seen = bSeen;
	look.seenFor = bSeen ? fNow - m_Frag.seenSince : 0.0f;
	look.lostFor = bSeen ? 0.0f : fNow - m_Frag.seenAt;
	look.speed = m_Frag.speed;
	look.sinceMine = fNow - m_Frag.lastThrow;

	for (const FragThrow& t : g_FragThrows[iSide])
	{
		if (t.fTime <= fNow && (t.vPlace - vPlace).Length() < 400.0f)
			look.sinceSide = std::min(look.sinceSide, fNow - t.fTime);
	}

	if (bSeen)
		look.group = FragGroupAt(EntityOrigin(pEnemy));

	UTIL_TraceLine(vGun, vPlace + Vector(0.0f, 0.0f, 8.0f), ignore_monsters, m_pEdict, &tr);
	look.screened = tr.flFraction < 0.98f;
	look.friends = false;

	// the search for friends last: it is the dear one
	if (!frag::yes(frag::decide(look)))
		return;

	look.friends = FragFriendsNear(vPlace);

	const frag::Why why = frag::decide(look);

	if (!frag::yes(why))
		return;

	// the throw that goes off nearest to the place, and where nothing stands between it and the men there; in the bot's own sight only from
	// BARE_LEAST on
	const auto trace = [&](const frag::Vec& vA, const frag::Vec& vB)
	{
		TraceResult t;
		frag::Hit hit;

		UTIL_TraceLine(Vector(vA.x, vA.y, vA.z), Vector(vB.x, vB.y, vB.z), ignore_monsters, m_pEdict, &t);
		hit.free = t.flFraction;
		hit.solid = t.fStartSolid != 0;
		hit.end = { t.vecEndPos.x, t.vecEndPos.y, t.vecEndPos.z };
		hit.normal = { t.vecPlaneNormal.x, t.vecPlaneNormal.y, t.vecPlaneNormal.z };
		return hit;
	};
	bool bScreened = false;
	const auto good = [&](const frag::Vec& v)
	{
		const Vector vBurst(v.x, v.y, v.z + 8.0f);
		TraceResult t;

		UTIL_TraceLine(vBurst, vPlace + Vector(0.0f, 0.0f, 30.0f), ignore_monsters, m_pEdict, &t);

		if (t.flFraction < 0.98f)
			return false;

		UTIL_TraceLine(vBurst, vGun, ignore_monsters, m_pEdict, &t);

		if (t.flFraction >= 0.98f && (vBurst - pev->origin).Length() < frag::BARE_LEAST)
			return false;

		bScreened = t.flFraction < 0.98f;
		return true;
	};
	frag::Throw shot;

	if (!frag::best({ vGun.x, vGun.y, vGun.z }, { vPlace.x, vPlace.y, vPlace.z }, { pev->velocity.x, pev->velocity.y, pev->velocity.z },
		std::max(CVAR_GET_FLOAT("sv_gravity"), 1.0f), std::min(std::max(gpGlobals->frametime, 0.005f), 0.05f), shot, trace, good))
	{
		g_Frag.nNoArc++;
		m_Frag.nextLook = fNow + 1.0f;
		return;
	}

	// a friend right in front of the hand would send it back
	{
		const frag::Vec vOut = frag::leaves(shot.pitch, shot.yaw, { pev->velocity.x, pev->velocity.y, pev->velocity.z });
		TraceResult t;

		UTIL_TraceLine(vGun, vGun + Vector(vOut.x, vOut.y, vOut.z).Normalize() * 250.0f, dont_ignore_monsters, m_pEdict, &t);

		if (t.flFraction < 1.0f && !FNullEnt(t.pHit) && ((t.pHit->v.flags & FL_CLIENT) || EntityIsSoldier(t.pHit)))
		{
			m_Frag.nextLook = fNow + 0.6f;
			return;
		}
	}

	// the look it throws with, for this one command
	const float fError = FRAG_AIM_ERROR * (1.0f - std::min(std::max(m_Profile.m_fAimSkill, 0.0f), 1.0f)) * haze::blur(HazeSight(), look.dist);
	const Vector vLook = pev->v_angle;

	pev->v_angle.x = shot.pitch + RANDOM_FLOAT(-fError, fError) * 0.5f;
	pev->v_angle.y = shot.yaw + RANDOM_FLOAT(-fError, fError);
	pev->v_angle.z = 0.0f;
	UTIL_FixAngles(&pev->v_angle);
	FakeClientCommand(m_pEdict, "ms_ability grenade");
	pev->v_angle = vLook;

	m_Frag.lastThrow = fNow;
	m_Frag.watchTo = fNow + 1.0f;
	m_Frag.grenade = 0;
	m_Frag.aimedAt[0] = vPlace.x;
	m_Frag.aimedAt[1] = vPlace.y;
	m_Frag.aimedAt[2] = vPlace.z;

	FragThrow& t = g_FragThrows[iSide][g_iFragNext[iSide]];

	g_iFragNext[iSide] = (g_iFragNext[iSide] + 1) % FRAG_SIDE_THROWS;
	t.fTime = fNow;
	t.vPlace = vPlace;

	if (why == frag::YES_GROUP)
		g_Frag.nGroup++;
	else
		g_Frag.nCover++;

	MechLog("throws a frag: %s, %d there, %.0f units, look %.0f up, runs %.0f, at rest after %.1f s, %.0f off, %s", frag::name(why), look.group, look.dist,
		-shot.pitch, pev->velocity.Length2D(), shot.rest, shot.off, bScreened ? "screened" : "in the open");

	if (!bScreened)
		RunForCover(vPlace, true);
}

// BOT OBJECTIVES (CHANGE 11)
//
// On a map that ts_assault, ts_uplink or ts_ctf runs, while tsm_bot_objectives is 1 and the round is live, a bot plays the
// mode's objectives. What the plugins publish on their entities says what there is to play (include\tsm_botobj.inc,
// docs\BOT_OBJECTIVES.txt):
//   tsm_cap       an Assault point or an Uplink zone: its holder, its reach, its number, its state, the side taking it, its
//                 progress, and how many of each side stand in it
//   tsm_uplink    the Uplink: where it lies or who carries it, and the seconds before it flies home
//   tsm_flag      a flag: whose it is, where it lies or who carries it, whether its carrier would score now, and its pad
// Once a second ObjNow reads them and objplan::plan (bot_objective.h) gives each bot a post at one of them:
//   TAKE, RETAKE, HOLD, GUARD   stand in a point or zone, or near a flag, and fight what comes
//   FETCH, RETURN               walk onto the uplink or a flag where it lies; the plugin hands it over
//   CARRY                       carry what it has taken to a zone, or to its side's pad, and fight only when it is hurt
//   ESCORT, HUNT                stay with, or go after, a carrier, a person's as well as a bot's
//   CLEAR                       go to the zone a carrier is heading for and kill whoever stands in it
// A quarter of each side is left to fight and roam as before, and so is any bot with no post. A bot that has one is given
// the task BOT_TASK_TS_OBJECTIVE: ObjLookForNewTasks queues it and ObjRunTask works it every think. The task keeps no phase of
// its own: each think it takes the post the plan has for the bot and works out from where the bot is whether to ask for a path
// (a FIND_PATH to a waypoint of the objective), walk straight to the mark or stand there. A fight pre-empts it and it resumes.
// A bot that gets nowhere gives its post up for OBJ_BLOCK_FOR seconds. The bots of a squad (the Officer's follow order), the
// citizens of a roleplay map and a bot held by the plugin play none of it. A plugin that publishes nothing, or a server without
// tsm_bot_objectives, leaves every bot as it was.

// STOCK CAPTURE GAME (CHANGE 12)
//
// TS plays a capture game of its own on a ctb_ or ctf_ map: a ts_briefcase base for each of two teams, and a flag (the briefcase)
// to take from the other team's base and carry to one's own. The match mode stays out of those maps (tsm_enabled 0), so no plugin
// publishes anything, and the game DLL keeps a flag's state in its own private members. What reaches a bot is read here and given to
// the same planner as H9's flags (BriefRefresh makes the K_FLAG rows; bot_briefcase.h keeps the state and the rules):
//   ts_briefcase  a base, a brush: its box and, from the map's key ownerteam, its team (CBotGlobals::KeyValue)
//   ts_flag       a flag lying loose, its team told by its glow. A flag that is carried is no entity
//   TSFlag        the user message: a flag was seeded at its base, taken or dropped, and who carries it
//   ScoreInfo     each player's team number. Nothing stamps pev->team in this game, and stock rcbot takes everyone for an enemy
//                 where it is 0, so a side is this number (ObjSideOf), and IsEnemy asks BriefEnemies
// It is played on a map with one base for each of two teams, while tsm_enabled is 0 and tsm_bot_stockobjectives is not 0. The posts
// are the flags' of CHANGE 11: FETCH the other team's flag at its base or dropped, CARRY it onto the middle of one's own base (the
// brush scores by touch, and only while one's own flag lies at its base), ESCORT the carrier, GUARD the own flag at its base,
// RETURN it when dropped, HUNT the carrier of it. A bot is sent to take a flag only with the 20 free inventory slots TS asks for
// (canTakeFlag, read from the speed the game gave it). The restraint, the task and the walk are CHANGE 11's.

// The building an attacker of Strategy was sent for, when it is at that post (CHANGE 29); nullptr else.
edict_t* StratAttackTarget(const int iIndex)
{
	if (iIndex < 1 || iIndex > MAX_PLAYERS)
		return nullptr;

	// the building the commander sent it for (CHANGE 30)
	if (const objplan::Order* pCmd = CmdOf(iIndex))
		return CmdBuilding(*pCmd);

	const ObjBot& st = g_ObjBot[iIndex];

	if (!st.bRunning || st.iRole != objplan::R_ATTACK)
		return nullptr;

	const int iRow = ObjRowOf(st.iObj);

	return iRow < 0 ? nullptr : ObjBuildingEdict(g_Obj, iRow);
}

// The side a bot plays for: pev->team where the plugin stamps it, TS's team number on its own capture game
int CBot::ObjSide() const
{
	return ObjSideOf(m_pEdict);
}

bool CBot::ObjPlay() const
{
	if (!gBotGlobals.IsMod(MOD_TS) || m_pEdict == nullptr || pev == nullptr || IsRoamer() || (pev->flags & FL_FROZEN))
		return false;

	// a bot under the commander's order plays it, whatever the objectives' switch says (CHANGE 30)
	if (CmdOf(ENTINDEX(m_pEdict)) != nullptr)
		return true;

	return m_stSquad == nullptr && ObjNow().bOn;
}

// A bot with nothing to do asks for a post. True when it has been given a task for one, or told to wait a moment for one.
bool CBot::ObjLookForNewTasks(const int iSchedule)
{
	if (!ObjPlay())
		return false;

	const int iIndex = ENTINDEX(m_pEdict);

	if (iIndex < 1 || iIndex > MAX_PLAYERS)
		return false;

	ObjBot& st = g_ObjBot[iIndex];
	const float fNow = gpGlobals->time;

	// a post that was queued and is gone without finishing: its path failed, or something flushed it (an order is never given up:
	// it ends when the plugin ends it)
	if (st.bRunning)
	{
		st.bRunning = false;

		if (!st.bCmd)
			ObjBlock(st, st.iObj, fNow + OBJ_BLOCK_FOR);
	}

	// the commander's order, ahead of the plan (CHANGE 30)
	if (const objplan::Order* pCmd = CmdOf(iIndex))
	{
		// a wave of orders asks for its paths over a few seconds, as a wave of posts does (ObjNow starts the count again each second)
		if (ObjNow().iStarts >= OBJ_STARTS_PER_READ)
		{
			AddTask(CBotTask(BOT_TASK_WAIT, iSchedule, nullptr, 0, 0.4f));
			return true;
		}

		g_Obj.iStarts++;

		st.bRunning = true;
		st.bCmd = true;
		st.iCmdSerial = pCmd->serial;
		st.iObj = 0;
		st.iRole = 0;
		st.iTarget = 0;
		st.iGoalWpt = -1;
		st.nAsks = 0;
		st.fNextAsk = 0.0f;
		st.bHere = false;
		st.bWalking = false;
		st.bNowhere = false;

		AddTask(CBotTask(BOT_TASK_TS_OBJECTIVE, iSchedule));
		return true;
	}

	st.bCmd = false;

	const objplan::Assign& a = ObjNow().assign[iIndex];

	if (a.role == objplan::R_NONE)
	{
		// held back by the limit on changes: wait a moment, so that the stock walk does not take it somewhere else first
		if (a.later)
		{
			AddTask(CBotTask(BOT_TASK_WAIT, iSchedule, nullptr, 0, 0.5f));
			return true;
		}

		return false;
	}

	const int iRow = ObjRowOf(a.obj);

	if (iRow < 0 || ObjIsBlocked(st, a.obj, fNow) || !objplan::roleValid(&g_Obj.row[iRow], a.role, ObjSide(), iIndex))
		return false;

	// a wave of bots arriving together would ask for their paths at once
	if (g_Obj.iStarts >= OBJ_STARTS_PER_READ)
	{
		AddTask(CBotTask(BOT_TASK_WAIT, iSchedule, nullptr, 0, 0.4f));
		return true;
	}

	g_Obj.iStarts++;

	st.bRunning = true;
	st.iObj = a.obj;
	st.iRole = static_cast<int>(a.role);
	st.iTarget = a.target;
	st.iGoalWpt = -1;
	st.nAsks = 0;
	st.fNextAsk = 0.0f;
	st.bHere = false;
	st.bWalking = false;
	st.fNextShuffle = fNow + RANDOM_FLOAT(OBJ_SHUFFLE_LEAST, OBJ_SHUFFLE_MOST);

	AddTask(CBotTask(BOT_TASK_TS_OBJECTIVE, iSchedule));

	// the first posts of a map, for the log
	static int s_iLogged = 0;

	if (s_iLogged < 60)
	{
		s_iLogged++;
		UTIL_LogPrintf("[RCBOT OBJ] %s (side %d) takes post %d at objective %d\n", m_szBotName, ObjSide(), st.iRole, a.obj);
	}

	return true;
}

// A follower off its way (CHANGE 65): a path no order of its own asked for (what it did before the order, or stock roaming), or one that leads it away
// from its place. True: that path is gone, and the order starts again from here. An open lift or door is left to it, and close by whatever it does.
bool CBot::FollowUpkeep(const bool bOrderRuns)
{
	const int iIndex = ENTINDEX(m_pEdict);
	ObjBot& st = g_ObjBot[iIndex];
	const float fNow = gpGlobals->time;
	const objplan::Order* pCmd = CmdOf(iIndex);
	const edict_t* pLeader = pCmd != nullptr && pCmd->kind == objplan::O_FOLLOW ? ObjPlayerEdict(pCmd->target) : nullptr;
	const Vector vWas = st.vLook;

	st.vLook = pev->origin;

	if (pLeader == nullptr || !IsAlive() || (pev->effects & EF_NODRAW) != 0 || (pev->origin - vWas).Length2D() > objplan::AWAY_STEP)
	{
		st.Away.clear();   // no follower, or it was put here (a respawn, a seat)

		if (pLeader == nullptr || !IsAlive() || (pev->effects & EF_NODRAW) != 0)
			return false;
	}

	st.fFollowed = fNow;

	const Vector vPlace = objplan::orderHasSpot(*pCmd) ? Vector(pCmd->x, pCmd->y, pCmd->z) : Vector(pLeader->v.origin);
	const float fLeft = (vPlace - pev->origin).Length2D();
	const CBotTask* pFront = m_Tasks.CurrentTask();
	const bool bPath = pFront != nullptr && pFront->Task() == BOT_TASK_FIND_PATH;
	const bool bMoved = (pev->origin - vWas).Length2D() <= objplan::AWAY_STEP;

	if (st.bHere && bOrderRuns)
		st.Away.clear();   // at its place; near it is not enough: that may be behind a wall

	const bool bAway = st.Away.look(bMoved ? fLeft - (vPlace - vWas).Length2D() : 0.0f, bPath, fLeft, vPlace.x, vPlace.y, fNow);

	if (!bPath || (m_pEnemy != nullptr && !FNullEnt(m_pEnemy)))
	{
		if (bAway)
			st.Away.clear();   // not now

		return false;
	}

	const bool bStray = !bOrderRuns && fLeft > objplan::ORDER_FOLLOW_FAR && (fNow >= st.fNextCut || st.fNextCut > fNow + 3.0f);

	if ((!bAway && !bStray) || m_Tasks.HasSchedule(BOT_SCHED_USE_LIFT) || m_Tasks.HasTask(BOT_TASK_WAIT_FOR_LIFT) || m_Tasks.HasTask(BOT_TASK_USE_DOOR_BUTTON))
	{
		if (bAway)
			st.Away.clear();

		return false;
	}

	(bAway ? st.nCutAway : st.nCutStock)++;

	if (CVAR_GET_FLOAT("rcbot_st_follow_log") > 0.0f)
		UTIL_LogPrintf("[RCBOT FOLLOW] %d: path cut, %s; %.0f from the place, path's goal %d, %.0f from the place, order runs %d, drops %d\n", iIndex,
			bAway ? "it led away" : "no order asked for it", fLeft, m_iWaypointGoalIndex,
			m_iWaypointGoalIndex >= 0 ? (WaypointOrigin(m_iWaypointGoalIndex) - vPlace).Length2D() : -1.0f, bOrderRuns, st.Away.drops);

	if (m_stSquad != nullptr)
		SetFollowTarget(nullptr);

	st.fNextCut = fNow + OBJ_ASK_AGAIN;
	st.bRunning = false;
	RoamForgetWay();
	return true;
}

// Once a think, before the tasks: how it is hurt, whether its post is still queued, and the choice of a new one. A bot that
// is walking one of the stock roam paths and has a post in the plan leaves the path for it.
void CBot::ObjUpkeep()
{
	if (!gBotGlobals.IsMod(MOD_TS) || m_pEdict == nullptr || pev == nullptr)
		return;

	const int iIndex = ENTINDEX(m_pEdict);

	if (iIndex < 1 || iIndex > MAX_PLAYERS)
		return;

	ObjBot& st = g_ObjBot[iIndex];
	const float fNow = gpGlobals->time;

	if (pev->health < st.fHealth - 0.5f)
		st.fHurtTime = fNow;

	st.fHealth = pev->health;

	if (st.fNextCheck > fNow)
		return;

	// four times a second, and not every bot in the same think
	st.fNextCheck = fNow + 0.25f + 0.01f * static_cast<float>(iIndex % 8);

	const bool bHasTask = m_Tasks.HasTask(BOT_TASK_TS_OBJECTIVE);

	// its post vanished from the queue without being finished
	if (st.bRunning && !bHasTask)
	{
		st.bRunning = false;

		if (!st.bCmd)
			ObjBlock(st, st.iObj, fNow + OBJ_BLOCK_FOR);
	}

	if (FollowUpkeep(bHasTask && st.bRunning && st.bCmd))
		return;

	if (bHasTask)
	{
		// the switch went off, the round ended, or a squad took the bot: its post ends
		if (!ObjPlay())
		{
			CBotTask Post;

			m_Tasks.GetTask(BOT_TASK_TS_OBJECTIVE, &Post);
			m_Tasks.FinishSchedule(Post.GetScheduleId());

			st.bRunning = false;
			m_stBotPaths.Destroy();
			m_iWaypointGoalIndex = -1;
			m_bMoveToIsValid = false;
		}
		else if (st.bRunning && st.bCmd && m_pEnemy == nullptr && (fNow >= st.fNextCut || st.fNextCut > fNow + 3.0f))
		{
			// A path was walked to its end before the order was looked at again (CHANGE 65): a follower passed his player by and ran on to where he
			// had been, or first ended the way of the order it had before
			const CBotTask* pFront = m_Tasks.CurrentTask();
			const objplan::Order* pCmd = pFront != nullptr && pFront->Task() == BOT_TASK_FIND_PATH ? CmdOf(iIndex) : nullptr;

			if (pCmd != nullptr)
			{
				const bool bFollows = pCmd->kind == objplan::O_FOLLOW;
				const bool bOther = pCmd->serial != st.iCmdSerial && (bFollows || st.bPathTracks);
				const edict_t* pLeader = bFollows ? ObjPlayerEdict(pCmd->target) : nullptr;
				const Vector vPlace = pLeader != nullptr && !objplan::orderHasSpot(*pCmd) ? Vector(pLeader->v.origin) : Vector(pCmd->x, pCmd->y, pCmd->z);
				const bool bStale = pLeader != nullptr && st.bPathTracks &&
					objplan::followPathStale((vPlace - st.vPathFor).Length2D(), std::min((vPlace - pev->origin).Length2D(), st.fAskLeft));

				if (bOther || bStale)
				{
					st.fNextCut = fNow + OBJ_ASK_AGAIN;
					st.bRunning = false;   // the order starts again, from here
					RoamForgetWay();
				}
			}
		}

		return;
	}

	if (fNow < st.fNextAdopt || !ObjPlay())
		return;

	st.fNextAdopt = fNow + 1.0f;

	// a post in the plan, or the commander's order (CHANGE 30), and the bot out on a stock walk: nothing else queued that matters
	const objplan::Assign& a = ObjNow().assign[iIndex];
	const bool bCmd = CmdOf(iIndex) != nullptr;

	// an order takes a bot out of a squad it follows (STRATEGY.txt 14.1)
	if (bCmd && m_stSquad != nullptr)
		SetFollowTarget(nullptr);

	const CBotTask* pFront = m_Tasks.CurrentTask();

	if ((!bCmd && a.role == objplan::R_NONE) || m_pEnemy != nullptr || pFront == nullptr || pFront->Task() != BOT_TASK_FIND_PATH ||
		(!bCmd && ObjIsBlocked(st, a.obj, fNow)))
		return;

	const int iRow = bCmd ? -1 : ObjRowOf(a.obj);

	if (!bCmd && (iRow < 0 || !objplan::roleValid(&g_Obj.row[iRow], a.role, ObjSide(), iIndex)))
		return;

	static const eBotTask s_Keep[] = { BOT_TASK_NORMAL_ATTACK, BOT_TASK_PICKUP_ITEM, BOT_TASK_USE, BOT_TASK_WAIT_FOR_LIFT,
		BOT_TASK_PUSH_PUSHABLE, BOT_TASK_THROW_GRENADE, BOT_TASK_FOLLOW_LEADER, BOT_TASK_FOLLOW_ENEMY, BOT_TASK_FIND_ENEMY_PATH,
		BOT_TASK_SEARCH_FOR_ENEMY, BOT_TASK_HUMAN_TOWER, BOT_TASK_USE_TELEPORT, BOT_TASK_USE_TELEPORTER, BOT_TASK_FIND_COVER_POS,
		BOT_TASK_HIDE, BOT_TASK_RELOAD, BOT_TASK_RANGE_ATTACK, BOT_TASK_USE_DOOR_BUTTON };

	for (const eBotTask iKeep : s_Keep)
	{
		if (m_Tasks.HasTask(iKeep))
			return;
	}

	if (m_Tasks.HasSchedule(BOT_SCHED_USE_LIFT) || m_Tasks.HasSchedule(BOT_SCHED_RUN_FOR_COVER))
		return;

	RoamForgetWay();
}

// The task of a bot with a post, every think. See BOT OBJECTIVES, above.
void CBot::ObjRunTask(bool& bDone)
{
	const int iIndex = ENTINDEX(m_pEdict);

	if (iIndex < 1 || iIndex > MAX_PLAYERS)
	{
		bDone = true;
		return;
	}

	ObjBot& st = g_ObjBot[iIndex];
	const float fNow = gpGlobals->time;

	if (!ObjPlay())
	{
		st.bRunning = false;
		bDone = true;
		return;
	}

	// the commander's order (CHANGE 30): one that ended, a new one, or one that comes over a post of the plan ends the task, and the
	// next think starts what is due
	const objplan::Order* pCmd = CmdOf(iIndex);

	if (st.bCmd ? (pCmd == nullptr || pCmd->serial != st.iCmdSerial) : pCmd != nullptr)
	{
		st.bRunning = false;
		bDone = true;
		return;
	}

	const ObjWorld& world = ObjNow();
	const objplan::Assign& a = world.assign[iIndex];
	const int iRow = st.bCmd ? -1 : ObjRowOf(a.obj);

	// the plan has no post for it now, or the post makes no sense any more: the task is done, and the next think asks again
	if (!st.bCmd && (a.role == objplan::R_NONE || iRow < 0 || ObjIsBlocked(st, a.obj, fNow) ||
		!objplan::roleValid(&world.row[iRow], a.role, ObjSide(), iIndex)))
	{
		st.bRunning = false;
		bDone = true;
		return;
	}

	// the plan's word is the bot's: a new post, or a carrier's new zone, starts the walk again
	const int iRole = static_cast<int>(a.role);

	if (!st.bCmd && (a.obj != st.iObj || iRole != st.iRole || a.target != st.iTarget))
	{
		st.iObj = a.obj;
		st.iRole = iRole;
		st.iTarget = a.target;
		st.iGoalWpt = -1;
		st.nAsks = 0;
		st.fNextAsk = 0.0f;
		st.bHere = false;
		st.bWalking = false;
	}

	const Vector vOrigin = pev->origin;

	Vector vMark(0, 0, 0);                           // where it wants to be
	float fHere = 0.0f;                              // how near across the floor is there
	bool bHold = false;                              // it stands there, in a ring, and walks about it now and then
	bool bTrack = false;                             // the mark is a player, who moves
	bool bStay = false;                              // it stays near the mark and follows when it gets far
	int iRing = -1;                                  // the row whose waypoints it may stand on
	bool bShuffle = true;                            // at its mark it walks among the row's waypoints now and then
	bool bFace = false;                              // at its mark it looks at vFace (CHANGE 29)
	Vector vFace(0, 0, 0);
	bool bUse = false;                               // at its mark it holds the use key (CHANGE 29)
	int iNearWpt = -1;                               // the waypoint nearest the mark, for a mark with no ring
	bool bNearestNow = false;                        // that waypoint is worked out from where the mark is now (a carrier, an order)
	bool bBuildGoals = false;                        // a builder: it walks to one of the few waypoints nearest its frame
	float fStayNear = OBJ_ESCORT_STAY;               // an escort or a follower stands this near its player
	float fStayFar = OBJ_ESCORT_FOLLOW;              // and walks after him when he is farther

	if (st.bCmd)
	{
		// the commander's order (CHANGE 30): a point, a zone, a building or a player of the side; objplan::orderShape says how
		const objplan::Order& c = *pCmd;
		const objplan::OrderShape s = objplan::orderShape(c);

		vMark = Vector(c.x, c.y, c.z + OBJ_WPT_HEIGHT);   // the plugin gives a floor point
		fHere = s.here;
		bHold = s.hold;
		bShuffle = false;
		bNearestNow = true;

		if (c.kind == objplan::O_ATTACK)
		{
			// near its building, outside it by the standoff, facing it; fallen, it stands where it is until the plugin ends the order
			const edict_t* pBld = CmdBuilding(c);

			if (pBld == nullptr)
			{
				vMark = vOrigin;
				fHere = ST_ATTACK_STANDOFF;
			}
			else
			{
				const Vector vMid = (pBld->v.absmin + pBld->v.absmax) * 0.5f;
				const Vector vHalf = (pBld->v.absmax - pBld->v.absmin) * 0.5f;

				vMark = Vector(vMid.x, vMid.y, pBld->v.absmin.z + OBJ_WPT_HEIGHT);
				fHere = std::sqrt(vHalf.x * vHalf.x + vHalf.y * vHalf.y) + ST_ATTACK_STANDOFF;
				bFace = true;
				vFace = vMid;
			}
		}
		else if (c.kind == objplan::O_FOLLOW)
		{
			// his player, while he lives and is of the side; else it stays where it is until the plugin ends the order
			const edict_t* pLeader = ObjPlayerEdict(c.target);

			if (pLeader == nullptr || pLeader->v.team != c.side || pLeader == m_pEdict)
			{
				vMark = vOrigin;
				fHere = objplan::ORDER_REACH;
				bHold = true;
			}
			else
			{
				bTrack = true;
				bStay = true;

				// its own place about him, which the plugin moves as he goes (CHANGE 65); vMark is that point already
				if (objplan::orderHasSpot(c))
				{
					fStayNear = objplan::ORDER_SPOT_NEAR;
					fStayFar = objplan::ORDER_SPOT_FAR;
				}
				else
				{
					vMark = pLeader->v.origin;
					fStayNear = objplan::ORDER_FOLLOW_NEAR;
					fStayFar = objplan::ORDER_FOLLOW_FAR;
				}
			}
		}
	}
	else
	{
	const objplan::Obj& o = world.row[iRow];

	vMark = Vector(o.x, o.y, o.z + OBJ_WPT_HEIGHT);
	iNearWpt = world.iNearWpt[iRow];
	bNearestNow = a.role == objplan::R_CARRY;
	bBuildGoals = a.role == objplan::R_BUILD;

	switch (a.role)
	{
	case objplan::R_TAKE:
	case objplan::R_RETAKE:
	case objplan::R_HOLD:
	case objplan::R_CLEAR:
	case objplan::R_GUARD:
		fHere = o.radius * OBJ_HERE_SHARE;
		bHold = true;
		iRing = iRow;
		break;

	case objplan::R_CARRY:
		bHold = true;

		if (o.kind == objplan::K_UPLINK)
		{
			// the zone it goes for; with none to go for it stands where it is
			const int iZone = ObjRowOf(a.target);

			if (iZone < 0)
			{
				vMark = vOrigin;
				fHere = OBJ_HERE_SHARE;
			}
			else
			{
				const objplan::Obj& z = world.row[iZone];

				vMark = Vector(z.x, z.y, z.z + OBJ_WPT_HEIGHT);
				fHere = z.radius * OBJ_HERE_SHARE;
				iRing = iZone;
			}
		}
		else
		{
			// a flag goes to the pad of its carrier's side, which is the pad of the flag that side owns; with no pad it stands where
			// it is
			const objplan::Obj* pPad = objplan::padFor(world.row, world.nRows, o);

			if (pPad == nullptr || (pPad->padX == 0.0f && pPad->padY == 0.0f && pPad->padZ == 0.0f))
			{
				vMark = vOrigin;
				fHere = OBJ_HERE_SHARE;
			}
			else
			{
				vMark = Vector(pPad->padX, pPad->padY, pPad->padZ + OBJ_WPT_HEIGHT);
				fHere = pPad->padReach > 0.0f ? pPad->padReach : std::max(40.0f, world.fPadRadius * OBJ_HERE_SHARE);
			}
		}

		break;

	case objplan::R_FETCH:
	case objplan::R_RETURN:
	{
		// where the thing lies now, and whether somebody has taken it since the plan was made
		const edict_t* pItem = ObjItemEdict(world, iRow);

		if (pItem == nullptr || pItem->v.aiment != nullptr)
		{
			g_Obj.fNextRead = 0.0f;
			st.bRunning = false;
			bDone = true;
			return;
		}

		vMark = pItem->v.origin;
		break;
	}

	// Strategy's buildings (CHANGE 29)
	case objplan::R_ATTACK:
	case objplan::R_DEFEND:
	case objplan::R_BUILD:
	{
		const edict_t* pBld = ObjBuildingEdict(world, iRow);

		if (pBld == nullptr)
		{
			g_Obj.fNextRead = 0.0f;
			st.bRunning = false;
			bDone = true;
			return;
		}

		const Vector vMin = pBld->v.absmin;
		const Vector vMax = pBld->v.absmax;
		const Vector vMid = (vMin + vMax) * 0.5f;

		// a point inside the box as near the given one as may be, 8 units in from its faces
		const auto inside = [](const float f, const float fLo, const float fHi)
		{
			return fHi - fLo > 16.0f ? std::max(fLo + 8.0f, std::min(fHi - 8.0f, f)) : (fLo + fHi) * 0.5f;
		};

		bHold = true;
		iRing = iRow;

		if (a.role == objplan::R_BUILD)
		{
			// the nearest point of the frame across the floor is the mark; there it looks at the nearest point of the frame from its
			// eye and holds the use key, which st_build's builders are (aim_slot: the eye's line within st_eng_range of the box)
			const Vector vEye = vOrigin + pev->view_ofs;

			vMark = Vector(std::max(vMin.x, std::min(vMax.x, vOrigin.x)), std::max(vMin.y, std::min(vMax.y, vOrigin.y)), o.z + OBJ_WPT_HEIGHT);
			fHere = ST_BUILD_REACH;
			bShuffle = false;
			bFace = true;
			vFace = Vector(inside(vEye.x, vMin.x, vMax.x), inside(vEye.y, vMin.y, vMax.y), inside(vEye.z, vMin.z, vMax.z));
			bUse = true;
		}
		else
		{
			vMark = Vector(vMid.x, vMid.y, o.z + OBJ_WPT_HEIGHT);
			fHere = o.radius + (a.role == objplan::R_ATTACK ? ST_ATTACK_STANDOFF : ST_DEFEND_NEAR);

			// an attacker stands and faces it: its eyes then list it, and FindEnemy takes it when nobody else is in sight
			if (a.role == objplan::R_ATTACK)
			{
				bShuffle = false;
				bFace = true;
				vFace = vMid;
			}
		}

		break;
	}

	case objplan::R_ESCORT:
	case objplan::R_HUNT:
	{
		const edict_t* pCarrier = ObjPlayerEdict(o.carrierSlot);

		if (pCarrier == nullptr)
		{
			g_Obj.fNextRead = 0.0f;
			st.bRunning = false;
			bDone = true;
			return;
		}

		vMark = pCarrier->v.origin;
		bTrack = true;
		bStay = a.role == objplan::R_ESCORT;
		break;
	}

	default:
		st.bRunning = false;
		bDone = true;
		return;
	}
	}

	const float fFlat = Vector(vMark.x - vOrigin.x, vMark.y - vOrigin.y, 0.0f).Length();
	const float fDz = vMark.z - vOrigin.z;

	bool bHere = false;

	if (bHold)
		bHere = fFlat <= fHere && std::fabs(fDz) <= OBJ_WPT_Z_RANGE;
	else if (bStay)
		bHere = fFlat <= (st.bHere ? fStayFar : fStayNear) && std::fabs(fDz) <= OBJ_WPT_Z_RANGE * 2.0f;
	else if (bTrack)
		bHere = fFlat <= OBJ_HUNT_CLOSE && std::fabs(fDz) <= OBJ_WPT_Z_RANGE;

	st.bHere = bHere;

	if (bHere)
	{
		st.bWalking = false;
		st.nAsks = 0;
		StopMoving();
		m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

		// a builder or an attacker of Strategy looks at its building; a builder holds the use key on it (CHANGE 29)
		if (bFace)
		{
			CBotTask* pPost = m_Tasks.CurrentTask();

			if (pPost != nullptr && pPost->Task() == BOT_TASK_TS_OBJECTIVE)
			{
				pPost->SetVector(vFace);
				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;
			}
		}

		if (bUse)
			pev->button |= IN_USE;

		// a bot holding a ring walks to another waypoint of it now and then, so that a ring of bots spreads
		if (bHold && bShuffle && iRing >= 0 && world.nWpt[iRing] > 1 && fNow >= st.fNextShuffle)
		{
			st.fNextShuffle = fNow + RANDOM_FLOAT(OBJ_SHUFFLE_LEAST, OBJ_SHUFFLE_MOST);

			const int iNth = RANDOM_LONG(0, world.nWpt[iRing] - 1);
			const int iPick = world.iWpt[iRing][iNth];

			if (objplan::flatDist(WaypointOrigin(iPick).x, WaypointOrigin(iPick).y, vOrigin.x, vOrigin.y) > OBJ_AT_GOAL)
				ObjAskPath(*this, st, iPick, fNow);
		}

		return;
	}

	m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;

	// the waypoint it walks to first
	int iGoal = st.iGoalWpt;

	if (!bTrack && iGoal == -1)
	{
		if (iRing >= 0 && world.nWpt[iRing] > 0)
		{
			// a builder walks to one of the waypoints nearest its frame (CHANGE 29), the others spread over the ring
			const int nGoals = bBuildGoals ? std::min(world.nWpt[iRing], ST_BUILD_GOALS) : world.nWpt[iRing];

			iGoal = world.iWpt[iRing][iIndex % nGoals];
		}
		else if (bNearestNow)
			iGoal = st.bCmd ? ObjWaypointToward(vMark) : ObjNearestWaypoint(vMark);
		else
			iGoal = iNearWpt;

		st.iGoalWpt = iGoal;
	}

	const bool bNearMark = fFlat <= OBJ_STRAIGHT_FLAT && std::fabs(fDz) <= OBJ_STRAIGHT_HEIGHT;
	bool bAsk = false;

	// OFF THE WAYPOINTS (CHANGE 36). A path starts at a waypoint in sight within REACHABLE_RANGE of the bot (BOT_TASK_FIND_PATH). On a
	// big map a commanded bot is often farther from all of them, having walked straight to a point of its last order: every path it
	// asked for failed, and it stood there, order after order. It walks straight instead, to its mark when that is near, else to the
	// nearest waypoint, and to the other of the two when it gets nowhere.
	if (st.bCmd && !bNearMark && (fNow >= st.fNextOff || st.fNextOff > fNow + 2.0f))
	{
		const bool bWas = st.bOff;

		st.fNextOff = fNow + 1.0f;
		st.bOff = WaypointLocations.NearestWaypoint(vOrigin, REACHABLE_RANGE, m_iLastFailedWaypoint) == -1;
		st.iOffWpt = -1;

		if (st.bOff)
		{
			float fBest = OBJ_OFF_FAR;
			bool bWalled = false;
			const bool bShut = st.bNowhere && (vMark - st.vNowhere).Length2D() <= OBJ_RETRACK_MOVE;   // straight on was blocked, to this place

			for (int i = 0; i < num_waypoints; i++)
			{
				if (!ObjWaypointUsable(i))
					continue;

				const float f = (WaypointOrigin(i) - vOrigin).Length();

				if (f >= fBest)
					continue;

				// a follower does not walk back to one that lies farther from its place (CHANGE 65)
				if (!objplan::offWaypointHelps(bTrack, bShut, fFlat, (WaypointOrigin(i) - vMark).Length2D()))
					continue;

				// one behind a wall leads nowhere (CHANGE 41); with none left it walks straight to its mark
				if (OffWalled(m_pEdict, vOrigin, WaypointOrigin(i)))
				{
					bWalled = true;
					continue;
				}

				fBest = f;
				st.iOffWpt = i;
			}

			if (bWalled)
				g_Off.nWalled++;
		}
		else
			st.bOffAlt = false;

		if (st.bOff && !bWas)
			g_Off.nBegun++;
		else if (!st.bOff && bWas)
			g_Off.nToWpt++;
	}

	if (st.bCmd && st.bOff && bNearMark)
	{
		st.bOff = false;
		g_Off.nToMark++;
	}

	OffLog(fNow);

	const bool bStraight = st.bCmd && bTrack && st.Away.straight && !bNearMark;   // CHANGE 65: its path led it away
	const bool bOff = (st.bCmd && st.bOff && !bNearMark) || bStraight;

	if (!bOff && !bNearMark && fNow >= st.fNextAsk)
	{
		if (bTrack)
		{
			// a carrier moves: a new path when it has gone far from where the last one was asked for
			bAsk = st.nAsks == 0 || Vector(vMark.x - st.vPathFor.x, vMark.y - st.vPathFor.y, 0.0f).Length() > OBJ_RETRACK_MOVE;

			if (bAsk)
			{
				iGoal = st.bCmd ? ObjWaypointToward(vMark) : ObjNearestWaypoint(vMark);
				st.vPathFor = vMark;
				st.fAskLeft = fFlat;
			}
		}
		else
			bAsk = st.nAsks < OBJ_ASKS_PER_MARK;

		// already at that waypoint: nothing to walk to by path
		if (iGoal < 0 || objplan::flatDist(WaypointOrigin(iGoal).x, WaypointOrigin(iGoal).y, vOrigin.x, vOrigin.y) <= OBJ_AT_GOAL)
			bAsk = false;

		// nearer its mark than that waypoint is: the path would lead back (CHANGE 63), unless it got nowhere from here
		if (bAsk && st.bCmd && !st.bNowhere && !detour::pathHelps((WaypointOrigin(iGoal) - vMark).Length2D(), fFlat))
			bAsk = false;
	}

	if (bAsk)
	{
		st.bNowhere = false;

		if (!bTrack)
			st.iGoalWpt = iGoal;
		st.bPathTracks = bTrack;

		ObjAskPath(*this, st, iGoal, fNow);
		return;
	}

	// straight to the mark: the last of the way, or a mark no path leads to; a bot that gets nowhere gives the post up
	if (bOff)
	{
		// no waypoint vouches for the ground here: it looks for a drop or water ahead and walks round it
		if (fNow >= st.fNextLook || st.fNextLook > fNow + 1.0f)
		{
			st.fNextLook = fNow + 0.2f;

			const Vector vTo = !bStraight && st.iOffWpt >= 0 && (fFlat > OBJ_OFF_STRAIGHT) != st.bOffAlt ? WaypointOrigin(st.iOffWpt) : vMark;
			Vector vDir = Vector(vTo.x - vOrigin.x, vTo.y - vOrigin.y, 0.0f);
			const float fLength = vDir.Length();

			st.vOffTo = vTo;

			if (fLength > 1.0f && (pev->flags & FL_ONGROUND) != 0)
			{
				constexpr float TURNS[7] = { 0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 105.0f, -105.0f };
				bool bSafe = false;

				vDir = vDir / fLength;

				for (const float fTurn : TURNS)
				{
					const float fRad = fTurn * 0.0174533f;
					const Vector vTry = Vector(vDir.x * std::cos(fRad) - vDir.y * std::sin(fRad), vDir.x * std::sin(fRad) + vDir.y * std::cos(fRad), 0.0f);

					if (!OffStepsSafe(m_pEdict, vOrigin, vTry))
						continue;

					bSafe = true;

					if (fTurn != 0.0f)
					{
						g_Off.nTurned++;
						st.vOffTo = vOrigin + vTry * 160.0f;
					}

					break;
				}

				if (!bSafe)
				{
					g_Off.nNoWay++;
					st.vOffTo = vOrigin;
				}
			}
		}

		SetMoveVector(st.vOffTo);
	}
	else
		SetMoveVector(vMark);

	// a far mark is no straight walk (CHANGE 63): bots whose three asks had failed ran to and fro along the base's wall, and that was progress
	if (st.bCmd && !bOff && !bNearMark && fFlat > OBJ_OFF_STRAIGHT && st.nAsks >= OBJ_ASKS_PER_MARK && fNow >= st.fNextAsk + OBJ_ASK_FAR)
	{
		st.iGoalWpt = -1;
		st.nAsks = 0;
	}

	if (!st.bWalking)
	{
		st.bWalking = true;
		st.vProgressFrom = vOrigin;
		st.fProgressTime = fNow;
	}
	else if ((vOrigin - st.vProgressFrom).Length() >= OBJ_PROGRESS_DISTANCE)
	{
		st.vProgressFrom = vOrigin;
		st.fProgressTime = fNow;
	}
	else if (fNow - st.fProgressTime > OBJ_PROGRESS_TIME)
	{
		// an order is never given up (the plugin lets it lapse): a new path is asked for (CHANGE 30)
		if (st.bCmd)
		{
			st.iGoalWpt = -1;
			st.nAsks = 0;
			st.fNextAsk = fNow + OBJ_ASK_AGAIN;
			st.bWalking = false;
			st.bOffAlt = bTrack && bOff && st.iOffWpt < 0 ? fFlat <= OBJ_OFF_STRAIGHT : !st.bOffAlt;   // a follower that had none left: one behind it now
			st.bNowhere = true;
			st.vNowhere = vMark;

			if (bStraight)
				st.Away.nowhere();

			if (bOff)
				g_Off.nNowhere++;

			return;
		}

		ObjBlock(st, st.iObj, fNow + OBJ_BLOCK_FOR);
		st.bRunning = false;
		bDone = true;
	}
}

// Whether a bot is running a flag or the uplink to its mark and has no mind for a fight on the way: a carrier looks for none
// and follows none while it has far to go, and is not hurt. Hurt, or where it is going, it fights.
bool CBot::ObjCarrierRuns() const
{
	if (m_pEdict == nullptr)
		return false;

	const int iIndex = ENTINDEX(m_pEdict);

	if (iIndex < 1 || iIndex > MAX_PLAYERS)
		return false;

	const ObjBot& st = g_ObjBot[iIndex];

	return st.bRunning && st.iRole == objplan::R_CARRY && !st.bHere && gpGlobals->time - st.fHurtTime > OBJ_HURT_GRACE;
}

bool CBot::WantToFindEnemy() const
{
	if (gBotGlobals.IsMod(MOD_TS)) {
		// a bot running the uplink or a flag to its mark looks for no fight on the way (CHANGE 11), nor one on its way under a
		// move order (CHANGE 30)
		if (ObjCarrierRuns() || CmdQuiet(m_pEdict))
			return false;

		// a roaming citizen looks for a fight only when it has one: its attacker, or the players it
		// is set against as an insurgent (CHANGE 8)
		return (!IsRoamer() || RoamWantsFight()) && !gBotGlobals.IsConfigSettingOn(BOT_CONFIG_DONT_SHOOT);
	}
	// can't shoot, bot don't shoot setting is on?
	if (HasCondition(BOT_CONDITION_CANT_SHOOT) ||
		gBotGlobals.IsConfigSettingOn(BOT_CONFIG_DONT_SHOOT)) {
		return false;
	}
	// Always find enemy in bumpercars, whatever the problem ;-P
	if (gBotGlobals.IsMod(MOD_BUMPERCARS)) {
		return true;
	}
	// Have a weapon?
	if (!HasCondition(BOT_CONDITION_HAS_WEAPON)) {
		return false;
	}
	/*if (gBotGlobals.IsMod(MOD_TFC))
	{
		if (m_bHasFlag)
		{
			// only shoot if heading to somewhere (keep running)
			if (m_stBotPaths.IsEmpty() || m_fPrevHealth > pev->health)
			{
				return false;
			}
		}
		else if (pev->playerclass == TFC_CLASS_SPY && pev->iuser3 == 1 && m_fPrevHealth > pev->health + 10)
		{
			return false;
		}
	}*/

	return true;
}

void CBot::LookForNewTasks()
{
	// A roaming citizen only ever walks and pauses: no pickups, objectives or anything else (CHANGE 8)
	if (IsRoamer())
	{
		StopMoving();
		RoamLookForNewTasks();
		return;
	}

	// Do a big check for new tasks
	///////////////////////////////
	bool bRoam = false;

	StopMoving();

	// Find a new task for the bot
	//////////////////////////////
	Vector vOrigin;

	int iBestStructureToBuild = 0;

	dataStack<edict_t*> tempStack;
	edict_t* pEntity;
	entvars_t* pEntitypev;

	float fDistance = 0.0f;
	float fNearestBuildableDist = 0.0f;
	float fNearestAmmoDispDist = 0.0f;
	float fNearestWeldableDist = 0.0f;
	float fNearestHealablePlayerDist = 0.0f;
	float fNearestCommandStationDist = 0.0f;
	float fNearestBuildPositionDist = 0.0f;
	float fNearestPickupEntityDist = 0.0f;
	float fNearestHiveDist = 0.0f;
	float fNearestResourceFountainDist = 0.0f;
	float fNearestHEVchargerDist = 0.0f;
	float fNearestHealthchargerDist = 0.0f;
	float fNearestButtonDist = 0.0f;

	edict_t* pNearestHEVcharger = nullptr;
	edict_t* pNearestHealthcharger = nullptr;
	edict_t* pNearestHealablePlayer = nullptr;
	edict_t* pNearestCommandStation = nullptr;
	edict_t* pNearestBuildable = nullptr;
	edict_t* pNearestAmmoDisp = nullptr;
	edict_t* pNearestWeldable = nullptr;
	// Nearest edict that an alien can build nearby
	///////////////////////////////////////////////
	edict_t* pNearestBuildEdict = nullptr;
	edict_t* pNearestPickupEntity = nullptr;
	edict_t* pNearestHive = nullptr;
	edict_t* pNearestResourceFountain = nullptr;
	edict_t* pNearestButton = nullptr;

	edict_t* pNearestScientist = nullptr;
	edict_t* pNearestBarney = nullptr;

	edict_t* pEnemyFlag = nullptr;

	bool bIsNS = gBotGlobals.IsNS();
	bool bIsMarine = bIsNS && IsMarine();
	bool bIsGorge = bIsNS && IsGorge();
	bool bCanBuild = bIsMarine || bIsGorge;
	bool bCanCommand = bIsMarine && gBotGlobals.GetCommander() == nullptr;
	bool bIsAlien = IsAlien();

	bool bNeedHealth = pev->health < pev->max_health * 0.75f;
	bool bNeedArmor = pev->armorvalue < static_cast<float>(VALVE_MAX_NORMAL_BATTERY) / 2;

	bool bCanUseScientist = !m_Tasks.HasSchedule(BOT_SCHED_USING_SCIENTIST);
	bool bCanUseBarney = !m_Tasks.HasSchedule(BOT_SCHED_USING_BARNEY);

	int iMod = gBotGlobals.m_iCurrentMod;

	char* szClassname;

	if (m_pLastEnemy && EntityIsAlive(m_pLastEnemy))
		m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY;
	else
		m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

	//tempStack = m_stBotVisibles;

	int iToBuild = 0;

	/////////////////////////////////////
	// Check Visibles for stuff right now
	m_pVisibles->resetIter();

	while ((pEntity = m_pVisibles->nextVisible()) != nullptr)
	{
		bool bCanBuildNearby;
		if (pEntity == m_pEdict)
			continue;

		bCanBuildNearby = false;

		pEntitypev = &pEntity->v;

		vOrigin = EntityOrigin(pEntity);

		fDistance = DistanceFrom(vOrigin);

		szClassname = const_cast<char*>(STRING(pEntitypev->classname));

		// --- new Tasks ---
		// MOD specific Stuff
		switch (iMod)
		{
		case MOD_DMC:
		{
			if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
			{
				if (CanPickup(pEntity))
				{
					fNearestPickupEntityDist = fDistance;
					pNearestPickupEntity = pEntity;
					continue;
				}
			}
		}
		break;
		case MOD_BUMPERCARS:
			if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist) {
				if (CanPickup(pEntity)) {
					fNearestPickupEntityDist = fDistance;
					pNearestPickupEntity = pEntity;
					continue;
				}
			}
			break;
			/*case MOD_TFC:
				if (pEntity->v.flags & FL_CLIENT && (HasWeapon(TF_WEAPON_MEDIKIT) && pEntitypev->health < pEntitypev->max_health * 0.5 && !pNearestHealablePlayer || fDistance < fNearestHealablePlayerDist))
				{
					pNearestHealablePlayer = pEntity;
					fNearestHealablePlayerDist = fDistance;
					continue;
				}

				if (m_fUseButtonTime < gpGlobals->time && (!pNearestButton || fNearestButtonDist < fDistance))
				{
					if (std::strncmp(szClassname, "func_door", 9) == 0 && pEntity->v.spawnflags & 256 || std::strstr(szClassname, "button") != NULL)
					{
						fNearestButtonDist = fDistance;
						pNearestButton = pEntity;
						continue;
					}
				}

				if (pEntitypev->flags & FL_MONSTER)
				{
					if (m_fNextBuildTime < gpGlobals->time && m_iTeam == gBotGlobals.TFC_getTeamViaColorMap(pEntity))
					{
						pNearestBuildable = pEntity;
						fNearestBuildableDist = fDistance;
					}
				}

				if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
				{
					if (CanPickup(pEntity))
					{
						fNearestPickupEntityDist = fDistance;
						pNearestPickupEntity = pEntity;
						continue;
					}
				}

				if (!pEnemyFlag)
				{
					// enemy flag?
					if (gBotGlobals.TFC_IsAvailableFlag(pEntity, pev->team, true))
					{
						pEnemyFlag = pEntity;
					}
				}

				break;
			case MOD_SVENCOOP:
				if (pEntity->v.waterlevel < 2 && pev->waterlevel < 2 && (HasWeapon(SVEN_WEAPON_MEDKIT) && pEntitypev->health < pEntitypev->max_health * 0.5 && !pNearestHealablePlayer || fDistance < fNearestHealablePlayerDist))
				{
					pNearestHealablePlayer = pEntity;
					fNearestHealablePlayerDist = fDistance;
					continue;
				}

				if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
				{
					if (CanPickup(pEntity))
					{
						fNearestPickupEntityDist = fDistance;
						pNearestPickupEntity = pEntity;
						continue;
					}
				}

				if (pEntity->v.frame == 0)
				{
					if (bNeedArmor && (!pNearestHEVcharger || fDistance < fNearestHEVchargerDist))
					{
						if (std::string(szClassname) == "func_recharge")
						{
							fNearestHEVchargerDist = fDistance;
							pNearestHEVcharger = pEntity;
						}
					}

					if (bNeedHealth && (!pNearestHealthcharger || fDistance < fNearestHealthchargerDist))
					{
						if (std::string(szClassname) == "func_healthcharger")
						{
							fNearestHealthchargerDist = fDistance;
							pNearestHealthcharger = pEntity;
						}
					}

					if (m_fUseButtonTime < gpGlobals->time && (!pNearestButton || fNearestButtonDist < fDistance))
					{
						if (std::strncmp(szClassname, "func_door", 9) == 0 && pEntity->v.spawnflags & 256 || std::strstr(szClassname, "button") != NULL)
						{
							fNearestButtonDist = fDistance;
							pNearestButton = pEntity;
							continue;
						}
					}
				}

				if (bCanUseScientist && m_fNextUseScientist < gpGlobals->time)
				{
					if (UTIL_EntityHasClassname(pEntity, "monster_scientist"))
					{
						//  if ( !UTIL_FriendlyHatesPlayer(pEntity,m_pEdict) )
						pNearestScientist = pEntity;
					}
				}

				if (bCanUseBarney && m_fNextUseBarney < gpGlobals->time)
				{
					if (UTIL_EntityHasClassname(pEntity, "monster_barney") || UTIL_EntityHasClassname(pEntity, "monster_otis"))
					{
						//  if ( !UTIL_FriendlyHatesPlayer(pEntity,m_pEdict) )
						pNearestBarney = pEntity;
					}
				}

				break;*/
		case MOD_TS:
			if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
			{
				if (CanPickup(pEntity))
				{
					fNearestPickupEntityDist = fDistance;
					pNearestPickupEntity = pEntity;
					continue;
				}
			}
			break;
		case MOD_GEARBOX:
			if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
			{
				if (CanPickup(pEntity))
				{
					fNearestPickupEntityDist = fDistance;
					pNearestPickupEntity = pEntity;
					continue;
				}
			}

			if (pEntity->v.frame == 0.0f)
			{
				if (bNeedArmor && (!pNearestHEVcharger || fDistance < fNearestHEVchargerDist))
				{
					if (std::string(szClassname) == "func_recharge")
					{
						fNearestHEVchargerDist = fDistance;
						pNearestHEVcharger = pEntity;
					}
				}

				if (bNeedHealth && (!pNearestHealthcharger || fDistance < fNearestHealthchargerDist))
				{
					if (std::string(szClassname) == "func_healthcharger")
					{
						fNearestHealthchargerDist = fDistance;
						pNearestHealthcharger = pEntity;
					}
				}

				if (m_fUseButtonTime < gpGlobals->time && (!pNearestButton || (fNearestButtonDist < fDistance)))
				{
					if (std::strncmp(szClassname, "func_door", 9) == 0 && pEntity->v.spawnflags & 256 ||
						(std::strstr(szClassname, "button") != nullptr))
					{
						fNearestButtonDist = fDistance;
						pNearestButton = pEntity;
					}
				}
			}
			break;
		case MOD_WW:
		{
			if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
			{
				if (CanPickup(pEntity))
				{
					fNearestPickupEntityDist = fDistance;
					pNearestPickupEntity = pEntity;
					continue;
				}
			}
		}
		break;
		case MOD_SI:
			if (!pNearestPickupEntity || fDistance < fNearestPickupEntityDist)
			{
				if (CanPickup(pEntity))
				{
					fNearestPickupEntityDist = fDistance;
					pNearestPickupEntity = pEntity;
					continue;
				}
			}

			if (pEntity->v.frame == 0.0f)
			{
				if (bNeedArmor && (!pNearestHEVcharger || fDistance < fNearestHEVchargerDist))
				{
					if (std::string(szClassname) == "func_recharge")
					{
						fNearestHEVchargerDist = fDistance;
						pNearestHEVcharger = pEntity;
					}
				}

				if (bNeedHealth && (!pNearestHealthcharger || fDistance < fNearestHealthchargerDist))
				{
					if (std::string(szClassname) == "func_healthcharger")
					{
						fNearestHealthchargerDist = fDistance;
						pNearestHealthcharger = pEntity;
					}
				}

				if (m_fUseButtonTime < gpGlobals->time && (!pNearestButton || (fNearestButtonDist < fDistance)))
				{
					if (std::strncmp(szClassname, "func_door", 9) == 0 && pEntity->v.spawnflags & 256 ||
						(std::strstr(szClassname, "button") != nullptr))
					{
						fNearestButtonDist = fDistance;
						pNearestButton = pEntity;
					}
				}
			}
			break;
		case MOD_FLF:
			break;
		case MOD_NS:

			if (bCanBuild)
			{
				if (EntityIsBuildable(pEntity))
				{
					if (!pNearestBuildable || fDistance < fNearestBuildableDist)
					{
						pNearestBuildable = pEntity;
						fNearestBuildableDist = fDistance;
					}
				}
			}

			if (bIsMarine)
			{
				if (pEntitypev->iuser3 == AVH_USER3_ARMORY || pEntitypev->iuser3 == AVH_USER3_ADVANCED_ARMORY)
				{
					if (!pNearestAmmoDisp || fDistance < fNearestAmmoDispDist)
					{
						pNearestAmmoDisp = pEntity;
						fNearestAmmoDispDist = fDistance;
						continue;
					}
				}

				if (!pNearestWeldable || fDistance < fNearestWeldableDist)
				{
					if (EntityIsWeldable(pEntity))
					{
						pNearestWeldable = pEntity;
						fNearestWeldableDist = fDistance;
						continue;
					}
				}

				if (bCanCommand && pEntitypev->iuser3 == AVH_USER3_COMMANDER_STATION)
				{
					if (!pNearestCommandStation || fDistance < fNearestCommandStationDist)
					{
						pNearestCommandStation = pEntity;
						fNearestCommandStationDist = fDistance;
						continue;
					}
				}
			}
			else if (bIsAlien)
			{
				if (bIsGorge)
				{
					if (m_fNextBuildTime < gpGlobals->time && (!pNearestBuildEdict || fDistance < fNearestBuildPositionDist))
					{
						iToBuild = BotFunc_GetStructureForGorgeBuild(pev, pEntitypev);

						if (iToBuild)
						{
							iBestStructureToBuild = iToBuild;
							pNearestBuildEdict = pEntity;
							fNearestBuildPositionDist = fDistance;
						}
					}

					if (EntityIsAlive(pEntity) && EntityIsAlien(pEntity) && pEntitypev->health < pEntitypev->max_health * 0.75f && (!pNearestHealablePlayer || fDistance < fNearestHealablePlayerDist))
					{
						// If not a structure, OK
						// if is a structure, must currently be built
						if (!EntityIsAlienStruct(pEntity) || !EntityIsBuildable(pEntity))
						{
							pNearestHealablePlayer = pEntity;
							fNearestHealablePlayerDist = fDistance;
						}
					}
					else if (pEntitypev->iuser3 == AVH_USER3_FUNC_RESOURCE && (!pNearestResourceFountain || fDistance < fNearestResourceFountainDist))
					{
						if (!HasVisitedResourceTower(pEntity))
						{
							pNearestResourceFountain = pEntity;
							fNearestResourceFountainDist = fDistance;
						}
					}
				}

				// let gorge check for buildings it can build near hive too
				if (pEntitypev->iuser3 == AVH_USER3_HIVE && (!pNearestHive || fDistance < fNearestHiveDist))
				{
					pNearestHive = pEntity;
					fNearestHiveDist = fDistance;
				}

				/*if ( ...... pNearestBuildable == NULL ...... )
				{//blah......
				iBestStructureToBuild = AVH_USER3_OFFENSE_CHAMBER;
				//......
			}*/
			}

			break;
		}
	}

	// require new schedule identifier for new task
	int iNewScheduleId = m_Tasks.GetNewScheduleId();

	switch (iMod)
	{
	case MOD_TS:
		if (!gBotGlobals.IsConfigSettingOn(BOT_CONFIG_TS_DONT_PICKUP_WEAPONS) && pNearestPickupEntity)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestPickupEntity));
			AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pNearestPickupEntity));
			AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pNearestPickupEntity));

			break;
		}

		// the objectives of a map the plugins run (CHANGE 11)
		if (ObjLookForNewTasks(iNewScheduleId))
			break;

		if (gBotGlobals.m_bTeamPlay || gBotGlobals.isMapType(NON_TS_TEAMPLAY))
		{
			int iWpt;

			if (!m_TSObjectives.IsEmpty())
			{
				TSObjective pObj = m_TSObjectives.Random();//m_TSObjectives.top();

				iWpt = WaypointLocations.NearestWaypoint(pObj.getOrigin(), REACHABLE_RANGE, m_iLastFailedWaypoint, false, false, true, nullptr);

				bRoam = (GetTeam() == 1 && !RANDOM_LONG(0, 2)) || (GetTeam() == 2 && !RANDOM_LONG(0, 10));

				if (!bRoam && iWpt != -1)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));

					edict_t* pUse = nullptr;

					while ((pUse = UTIL_FindEntityInSphere(pUse, WaypointOrigin(iWpt), 100)) != nullptr)
					{
						// if classname is "ts_hack" or "ts_bomb"...
						if (std::strcmp("ts_hack", STRING(pUse->v.classname)) == 0 ||
							std::strcmp("ts_bomb", STRING(pUse->v.classname)) == 0) {
							break;
						}
					}

					if (GetTeam() == 1)
						AddTask(CBotTask(BOT_TASK_DEFEND, iNewScheduleId));
					else if (pUse)
						AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pUse, 0, 9, Vector(0, 0, 0)));

					break;
				}
			}
			//else
			//	ALERT(at_console,"WTF??? %s has no objectives\n",m_szBotName);

			iWpt = WaypointFindRandomGoal(pev->origin, m_pEdict, H9_WorldSpan(), -1, W_FL_ENDLEVEL, &m_FailedGoals);

			if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
			{
				AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iWpt, -1));
				break;
			}

			//W_FL_ENDLEVEL
		}

		bRoam = true;

		break;
	case MOD_BUMPERCARS:
		if (pNearestPickupEntity)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestPickupEntity));
			AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pNearestPickupEntity));
			break;
		}

		bRoam = true;

		break;
	case MOD_NS:
		if (bIsMarine)
		{
			// can I see a buildable object?
			if (pNearestBuildable)
			{
				// TODO:::Use real SCHEDULES.. arghhh!!!
				AddPriorityTask(CBotTask(BOT_TASK_BUILD, iNewScheduleId, pNearestBuildable));
				AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestBuildable, 0, 0, Vector(0, 0, 0), 30.0f));

				m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
				//m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId,60.0f);

				break;
			}
			// can I use an ammo disp?
			if (pNearestAmmoDisp &&
				//m_bCanUseAmmoDispenser &&
				m_pCurrentWeapon &&
				m_pCurrentWeapon->HasWeapon(m_pEdict) &&
				m_pCurrentWeapon->CanGetMorePrimaryAmmo())
			{
				AddPriorityTask(CBotTask(BOT_TASK_USE_AMMO_DISP, iNewScheduleId, pNearestAmmoDisp, 0, 0, EntityOrigin(pNearestAmmoDisp)));
				AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestAmmoDisp));
				break;
			}
			// Got something to weld?
			if (pNearestWeldable && HasWeapon(static_cast<int>(NSWeapon::WELDER)))
			{
				AddPriorityTask(CBotTask(BOT_TASK_WELD_OBJECT, iNewScheduleId, pNearestWeldable, 0, 0, EntityOrigin(pNearestWeldable)));
				AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestWeldable));
				break;
			}
			// no commanding yet
			/*else if ( gBotGlobals.IsConfigSettingOn(BOT_CONFIG_COMMANDING) && pNearestCommandStation )
			{
			AddPriorityTask(CBotTask(BOT_TASK_USE,iNewScheduleId,pNearestCommandStation,0,0,EntityOrigin(pNearestCommandStation)));
			AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,iNewScheduleId,pNearestCommandStation));
		}*/
		// Nothing else to do...?
			else if (gBotGlobals.GetCommander())// a commander is in the console
			{
				if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_WAIT_FOR_ORDERS))
				{
					if (!m_bHasAskedForOrder)
					{
						if (m_fNextUseSayMessage < gpGlobals->time)
						{
							// Ask for a new order...
							Impulse(ORDER_REQUEST);
							// Asked for an order now, so don't try for another while.
							m_bHasAskedForOrder = true;
							// look around for some thing to do.
							m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

							m_fNextUseSayMessage = gpGlobals->time + RANDOM_FLOAT(8.0f, 12.0f);

							if (CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(gBotGlobals.GetCommander()))
							{
								pClient->AddNewToolTip(BOT_TOOL_TIP_COMMANDER_MARINE_ORDER);
							}
						}
					}

					// Let the bot wait for his next order
					//AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_ORDERS,0));
					StopMoving();

					break;
				}
			}

			bRoam = true;
		}
		else if (IsAlien())
		{
			bool bNotCombatMap = !gBotGlobals.IsCombatMap();

			m_bHasGestated = !IsSkulk();

			if (bIsGorge)
			{
				CActionUtilities actions;

				int iNumResourceFountains = UTIL_CountEntities("func_resource");
				int iNumAlienResourceTowers = UTIL_CountEntities("alienresourcetower");
				float fNumResourceTowers = 1.0f;

				if (iNumResourceFountains > 0)
					fNumResourceTowers = 1.0f - static_cast<float>(iNumAlienResourceTowers) / iNumResourceFountains;

				//-au2

				float fHiveResources = static_cast<float>(m_iResources) / NS_HIVE_RESOURCES;
				float fStructResources = static_cast<float>(m_iResources) / (NS_DEFENSE_CHAMBER_RESOURCES * 2);
				float fResTowerResources = static_cast<float>(m_iResources) / NS_RESOURCE_TOWER_RESOURCES;
				float fBuildableHealth = 0.0f;
				float fHealHealthUtility = 0.0f;

				/*
				gBotGlobals.m_fHiveImportance = 1.0f;
				gBotGlobals.m_fResTowerImportance = 0.7f;
				gBotGlobals.m_fHealingImportance = 0.75f;
				gBotGlobals.m_fStructureBuildingImportance = 0.4f;
				gBotGlobals.m_fRefillStructureImportance = 0.5f;
				*/
				fStructResources = std::min(fStructResources, 1.0f);

				fStructResources *= gBotGlobals.m_fStructureBuildingImportance;//0.4f;

				/*if ( iBestStructureToBuild )
				{
					switch ( iBest
					UTIL_CountEntitiesInRange();
				}*/

				fResTowerResources = std::min(fResTowerResources, 1.0f);

				fResTowerResources *= fNumResourceTowers * gBotGlobals.m_fResTowerImportance;//0.7);//0.75f;

				fHiveResources = std::min(fHiveResources, 1.0f);

				fHiveResources *= gBotGlobals.m_fHiveImportance;

				if (pNearestBuildable)
					fBuildableHealth = 1.0f - pNearestBuildable->v.fuser1 / 1000;

				fBuildableHealth *= gBotGlobals.m_fRefillStructureImportance;//0.5;

				if (pNearestHealablePlayer)
					fHealHealthUtility = (1.0f - pNearestHealablePlayer->v.health / pNearestHealablePlayer->v.max_health) * 0.5f;

				fHealHealthUtility *= gBotGlobals.m_fHealingImportance;//0.75;

				actions.add(BOT_CAN_HEAL, iNumAlienResourceTowers && pNearestHealablePlayer != nullptr, fHealHealthUtility);
				actions.add(BOT_CAN_BUILD_HIVE, iNumAlienResourceTowers && !gBotGlobals.IsCombatMap() && pNearestHive && UTIL_CanBuildHive(&pNearestHive->v), fHiveResources);
				actions.add(BOT_CAN_REFILL_STRUCT, !gBotGlobals.IsCombatMap() && pNearestBuildable != nullptr, fBuildableHealth);
				actions.add(BOT_CAN_BUILD_STRUCT, iNumAlienResourceTowers && !gBotGlobals.IsCombatMap() && iBestStructureToBuild, fStructResources);
				actions.add(BOT_CAN_BUILD_RESOURCE, !gBotGlobals.IsCombatMap() && pNearestResourceFountain, fResTowerResources);

				eCanDoStuff action = actions.getBestAction();

				/*
				int iRand;
				dataUnconstArray<eCanDoStuff> iThingsICanDo;

				// heal a player
				if ( pNearestHealablePlayer )
				{
					iThingsICanDo.Add(BOT_CAN_HEAL);
				}

				if ( bNotCombatMap )
				{
					//if ( iNumResourceTowers >= 2 )
					//{
					if ( pNearestHive )
					{
						if ( UTIL_CanBuildHive(&pNearestHive->v))
						{
							iThingsICanDo.Add(BOT_CAN_BUILD_HIVE);
						}
					}

					if ( iBestStructureToBuild != 0 )
					{
						iThingsICanDo.Add(BOT_CAN_BUILD_STRUCT);
					}
					//}

					if ( pNearestBuildable )
						// build a non-built offensechamber etc..
					{
						iThingsICanDo.Add(BOT_CAN_REFILL_STRUCT);
					}

					if ( pNearestResourceFountain )
					{
						if ( !UTIL_FuncResourceIsOccupied(pNearestResourceFountain) )
						{
							iThingsICanDo.Add(BOT_CAN_BUILD_RESOURCE);
						}
					}
				}
				*/
				// stop going gorge, look for a new species to evolve into
				if (bNotCombatMap && UTIL_SpeciesOnTeam(AVH_USER3_ALIEN_PLAYER2, true) > UTIL_PlayersOnTeam(TEAM_ALIEN) * gBotGlobals.m_fGorgeAmount)
				{
					m_bHasGestated = false;
				}
				else if (action != BOT_CAN_NONE)//!iThingsICanDo.IsEmpty() )
				{
					switch (action)//iThingsICanDo.Random() )
					{
					case BOT_CAN_BUILD_HIVE:
						if (bNotCombatMap)
						{
							//see if hive is undefended...
							AddTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_HIVE_RESOURCES));
							AddTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, pNearestHive, ALIEN_BUILD_HIVE));

							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
							m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(55.0f, 65.0f));
						}
						break;
					case BOT_CAN_BUILD_RESOURCE:
						if (bNotCombatMap)
						{
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestResourceFountain, NS_RESOURCE_TOWER_RESOURCES));
							AddTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_RESOURCE_TOWER_RESOURCES));
							AddTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, pNearestResourceFountain, ALIEN_BUILD_RESOURCES));
							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
						}
						break;
					case BOT_CAN_REFILL_STRUCT: // already built but needs health
						if (bNotCombatMap)
						{
							AddPriorityTask(CBotTask(BOT_TASK_BUILD, iNewScheduleId, pNearestBuildable));
							AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestBuildable));
							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);

							// should be nearby and shouldn't take to long to complete
							// if takes too long then forget it for now (set the time)
							m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(25.0f, 35.0f));
							break;
						}
						break;
					case BOT_CAN_BUILD_STRUCT:
						if (bNotCombatMap)
						{
							if (fNearestBuildPositionDist < 96) // too close
								AddPriorityTask(CBotTask(BOT_TASK_AVOID_OBJECT, iNewScheduleId, pNearestBuildEdict, 0, 2.0f));

							AddPriorityTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, nullptr, iBestStructureToBuild));

							switch (iBestStructureToBuild)
							{
							case ALIEN_BUILD_OFFENSE_CHAMBER:
								AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_OFFENSE_CHAMBER_RESOURCES));
								break;
							case ALIEN_BUILD_DEFENSE_CHAMBER:
								AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_DEFENSE_CHAMBER_RESOURCES));
								break;
							case ALIEN_BUILD_SENSORY_CHAMBER:
								AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_SENSORY_CHAMBER_RESOURCES));
								break;
							case ALIEN_BUILD_MOVEMENT_CHAMBER:
								AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_MOVEMENT_CHAMBER_RESOURCES));
							}

							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
							m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(30.0f, 40.0f));
							break;
						}
						break;
					case BOT_CAN_HEAL:
						AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestHealablePlayer));

						if (UTIL_EntityIsHive(pNearestHealablePlayer))
						{
							AddTask(CBotTask(BOT_TASK_MOVE_TO_VECTOR, iNewScheduleId, nullptr, 0, 32.0f, UTIL_GetGroundVector(pNearestHealablePlayer) + Vector(0, 0, pev->size.z / 2)));
						}

						AddTask(CBotTask(BOT_TASK_HEAL_PLAYER, iNewScheduleId, pNearestHealablePlayer));
						break;
					case BOT_CAN_NONE:
						break;
					default:;
					}
				}
				else
				{
					CActionUtilities buildactions;

					/*float fNumHives = 1.0f - (float)UTIL_GetNumHives()/3;
					float fHiveUtility = ((float)m_iResources/NS_HIVE_RESOURCES);
					float fResTowerUtility = ((float)m_iResources/NS_RESOURCE_TOWER_RESOURCES);
					float fHealHealthUtility = 0.0f;

					  if ( fResTowerUtility > 1.0f )
					  fResTowerUtility = 1.0f;

						//fResTowerUtility *= 0.75f;

						  if ( fHiveUtility > 1.0f )
						  fHiveUtility = 1.0f;

							fHiveUtility *= fNumHives;
							fResTowerUtility *= (fNumResourceTowers*0.7);
					*/
					if (fHiveResources == 0.0f && UTIL_GetNumHives() < 3)
						fHiveResources = gBotGlobals.m_fHiveImportance / static_cast<float>(UTIL_GetNumHives() + 1);
					if (fResTowerResources == 0.0f)
						fResTowerResources = gBotGlobals.m_fResTowerImportance / static_cast<float>(UTIL_CountEntities("alienresourcetower") + 1);

					actions.add(BOT_CAN_BUILD_HIVE, iNumAlienResourceTowers && !gBotGlobals.IsCombatMap(), fHiveResources);//fHiveUtility);
					actions.add(BOT_CAN_BUILD_RESOURCE, !gBotGlobals.IsCombatMap(), fResTowerResources);//fResTowerUtility);

					action = actions.getBestAction();

					int iRand = 0;

					if (action == BOT_CAN_NONE)
						iRand = RANDOM_LONG(1, 2);
					/*
					int iRand;
					// capture 3 resource towers before attempting hive
					if ( iNumResourceTowers >= 3 )
						iRand = RANDOM_LONG(0,1);
					else
						iRand = 1;
					*/
					// Find un-built Hives/resource fountains
					if (action == BOT_CAN_BUILD_HIVE || iRand == 1)//iRand == 0 )
					{
						if (UTIL_GetNumHives() < 3)
						{
							if (edict_t* pHive = UTIL_GetRandomUnbuiltHive())
							{
								AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pHive));
								AddTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, pHive, NS_HIVE_RESOURCES));
								AddTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, pHive, ALIEN_BUILD_HIVE));

								m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
								m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(55.0f, 65.0f));
							}
						}
					}
					else// if ( (action == BOT_CAN_BUILD_RESOURCE) || (iRand == 2) )
					{
						if (edict_t* pFuncResource = UTIL_FindRandomUnusedFuncResource(this))
						{
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pFuncResource));
							AddTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, pFuncResource, NS_RESOURCE_TOWER_RESOURCES));
							AddTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, pFuncResource, ALIEN_BUILD_RESOURCES));

							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
							m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(70.0f, 80.0f));
						}
					}
				}

				// restore memory
				//iThingsICanDo.Clear();
			}
			else if (IsFade())
			{
				if (pev->health < pev->max_health)
				{
					AddPriorityTask(CBotTask(BOT_TASK_HEAL_PLAYER, 0, m_pEdict));
					break;
				}
			}

			if (!m_pLastEnemy && m_fAttemptEvolveTime < gpGlobals->time)
			{
				if (bNotCombatMap && !m_bHasGestated)
				{
					int iRand = RANDOM_LONG(0, 100);

					// Not enough gorges on team?
					bool bGoGorge = true;

					if (UTIL_SpeciesOnTeam(AVH_USER3_ALIEN_PLAYER2) >= UTIL_PlayersOnTeam(TEAM_ALIEN) *
						gBotGlobals.m_fGorgeAmount)
						bGoGorge = false;
					//else if (this->m_Profile.m_GorgePercent > 0)
					//	bGoGorge = true;

					if (bGoGorge)
					{
						if (m_iResources < NS_GORGE_RESOURCES)
							bGoGorge = false;
					}

					if (bGoGorge /*&& !gBotGlobals.IsCombatMap()*/)
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_EVOLVE, 0, nullptr, ALIEN_LIFEFORM_TWO));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
					// pick a new species to go..
					if (m_iResources >= NS_ONOS_RESOURCES && iRand <= this->m_Profile.m_OnosPercent)
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_EVOLVE, 0, nullptr, ALIEN_LIFEFORM_FIVE));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
					if (m_iResources >= NS_FADE_RESOURCES && iRand <= this->m_Profile.m_FadePercent)
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_EVOLVE, 0, nullptr, ALIEN_LIFEFORM_FOUR));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
					if (m_iResources >= NS_LERK_RESOURCES && iRand <= this->m_Profile.m_LerkPercent)
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_EVOLVE, 0, nullptr, ALIEN_LIFEFORM_THREE));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
				}

				// do some upgrading
				// ...
				if (gBotGlobals.m_bCanUpgradeDef)
				{
					if (!HasUpgraded(BOT_UPGRADE_DEF))
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_UPGRADE, 0, nullptr, BOT_UPGRADE_DEF));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
				}

				if (gBotGlobals.m_bCanUpgradeMov)
				{
					if (!HasUpgraded(BOT_UPGRADE_MOV))
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_UPGRADE, 0, nullptr, BOT_UPGRADE_MOV));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
				}

				if (gBotGlobals.m_bCanUpgradeSens)
				{
					if (!HasUpgraded(BOT_UPGRADE_SEN))
					{
						AddPriorityTask(CBotTask(BOT_TASK_ALIEN_UPGRADE, 0, nullptr, BOT_UPGRADE_SEN));
						m_fAttemptEvolveTime = gpGlobals->time + 1.0f;
						break;
					}
				}
			}

			bRoam = m_Tasks.NoTasksLeft();
		}
		break;
		/*case MOD_TFC:

			if (m_bHasFlag)
			{
				bRoam = true;
				break;
			}

			switch (pev->playerclass)
			{
			case TFC_CLASS_DEMOMAN:

				if (m_bPlacedPipes)
				{
				}
				else if (pEnemyFlag)
				{
					AddTask(CBotTask(BOT_TASK_TFC_PLACE_PIPES, iNewScheduleId, pEnemyFlag, 0, 0, EntityOrigin(pEnemyFlag)));
				}

				if (m_fLastPlaceDetpack + 60.0f < gpGlobals->time && !iDetPackWaypoints.IsEmpty())
				{
					int wpt = iDetPackWaypoints.Random();
					AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, wpt, -1));
					AddTask(CBotTask(BOT_TASK_TFC_PLACE_DETPACK, iNewScheduleId));
				}

				break;
			case TFC_CLASS_ENGINEER:

				if (getSentry() && SentryNeedsRepaired())
				{
					RepairSentry(iNewScheduleId);
				}
				else if (pNearestBuildable)
				{
					AddTask(CBotTask(BOT_TASK_TFC_REPAIR_BUILDABLE, iNewScheduleId, pNearestBuildable));
				}

				break;
				case TFC_CLASS_MEDIC:
				{
					if (pNearestHealablePlayer && pNearestHealablePlayer != m_pEdict)
					{
						CBotWeapon* pWeapon = m_Weapons.GetWeapon(TF_WEAPON_MEDIKIT);

						// check if I've got the medkit
						if (pWeapon)
						{
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestHealablePlayer));
							AddTask(CBotTask(BOT_TASK_HEAL_PLAYER, iNewScheduleId, pNearestHealablePlayer));
							break;
						}
					}
				}
				break;
				case TFC_CLASS_SNIPER:

					break;
				case TFC_CLASS_SPY:

					if (!m_bIsDisguised)
					{
						if (m_pLastEnemy && pev->iuser3 != 1 && pev->waterlevel == 0)
							AddTask(CBotTask(BOT_TASK_TFC_FEIGN_DEATH, iNewScheduleId));

						// disguise
						AddTask(CBotTask(BOT_TASK_TFC_DISGUISE, iNewScheduleId));
					}
					else if (m_bIsDisguised && pev->iuser3 == 1)
						AddTask(CBotTask(BOT_TASK_TFC_FEIGN_DEATH, iNewScheduleId));
					else
					{
						CRememberPosition* position = m_vRememberedPositions.getSentryPosition();

						if (position && position->getEntity())
						{
							Vector vPos = position->getEntity()->v.origin;
							int iCoverWpt = WaypointLocations.GetCoverWaypoint(vPos, vPos, &m_FailedGoals);

							if (iCoverWpt != -1)
							{
								AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iCoverWpt, -1));
								AddTask(CBotTask(BOT_TASK_THROW_GRENADE, iNewScheduleId, NULL, 0, 0, vPos));

								if (position->getEntity())
									AddTask(CBotTask(BOT_TASK_NORMAL_ATTACK, iNewScheduleId, position->getEntity()));
							}
						}
					}
					break;
			default:
				break;
			}

			// A button nearby?
			if (pNearestButton)
			{
				AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestButton));
				AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pNearestButton));

				m_fUseButtonTime = gpGlobals->time + 5.0;

				break;
			}

			// need health and a health waypoint nearby ?
			if (bNeedHealth)
			{
				int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, 2000.0, -1, W_FL_HEALTH, &m_FailedGoals);

				if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, NULL, iWpt, -1));
					break;
				}
			}

			if (pNearestPickupEntity)
			{
				AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestPickupEntity));
				AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pNearestPickupEntity));
				break;
			}

			bRoam = m_Tasks.NoTasksLeft();
			break;
			case MOD_SVENCOOP:
				// If bot NEEDS some weapons to kill something
				if (HasCondition(BOT_CONDITION_NEED_WEAPONS))
				{
					// look for weapons

					int i;
					char* szWeapon;
					CWeapon* pWeapon;
					edict_t* pSearchWeapon;
					edict_t* pFoundWeapon = NULL;
					float fWeaponDist;
					float fNearestWeaponDist = 4096;

					// find a weapon in my list of weapons I need
					for (i = 1; i < MAX_WEAPONS; i++)
					{
						if (m_iWeaponsNeeded[i] == 1)
						{
							pWeapon = gBotGlobals.m_Weapons.GetWeapon(i);

							if (!pWeapon)
								continue;

							szWeapon = pWeapon->GetClassname();

							if (!szWeapon)
								continue;

							pSearchWeapon = NULL;

							// find a weapon I need
							while ((pSearchWeapon = UTIL_FindEntityByClassname(pSearchWeapon, szWeapon)) != NULL)
							{
								if (!CanPickup(pSearchWeapon))
									continue;

								if ((fWeaponDist = DistanceFromEdict(pSearchWeapon)) < fNearestWeaponDist)
								{
									fNearestWeaponDist = fWeaponDist;
									pFoundWeapon = pSearchWeapon;
								}
							}
						}
					}

					// found?
					if (pFoundWeapon)
					{
						int iNewScheduleId = m_Tasks.GetNewScheduleId();
						int iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pFoundWeapon), REACHABLE_RANGE, m_iLastFailedWaypoint, true, false, true, &m_FailedGoals);

						if (iWpt != -1)
						{
							// get it
							AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pFoundWeapon));
							RemoveCondition(BOT_CONDITION_NEED_WEAPONS);
							break; // done got a task...
						}
					}
				}

				// Found a guy to heal?
				if (pNearestHealablePlayer && pNearestHealablePlayer != m_pEdict)
				{
					CBotWeapon* pWeapon = m_Weapons.GetWeapon(SVEN_WEAPON_MEDKIT);

					// check if I've got the medkit
					if (pWeapon && !pWeapon->OutOfAmmo())
					{
						AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestHealablePlayer));
						AddTask(CBotTask(BOT_TASK_HEAL_PLAYER, iNewScheduleId, pNearestHealablePlayer));
						break;
					}
				}

				// something I can pick up?
				if (pNearestPickupEntity)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestPickupEntity));
					AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pNearestPickupEntity));
					break;
				}

				// Hev charger nearby and I need armour...?
				if (pNearestHEVcharger)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestHEVcharger));
					AddTask(CBotTask(BOT_TASK_USE_HEV_CHARGER, iNewScheduleId, pNearestHEVcharger));
					break;
				}

				// Health charger nearby and need armour?
				if (pNearestHealthcharger)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestHealthcharger));
					AddTask(CBotTask(BOT_TASK_USE_HEALTH_CHARGER, iNewScheduleId, pNearestHealthcharger));
					break;
				}

				// A button nearby?
				if (pNearestButton)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestButton));

					if (std::strncmp(STRING(pNearestButton->v.classname), "momentary", 9))
						AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pNearestButton));
					else
						AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pNearestButton, 0, RANDOM_FLOAT(10.0, 15.0)));

					m_fUseButtonTime = gpGlobals->time + 5.0;

					break;
				}

				// Haven't got a weapon???
				if (!HasCondition(BOT_CONDITION_HAS_WEAPON))
				{
					// find one
					int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, H9_WorldSpan(), -1, W_FL_WEAPON, &m_FailedGoals);

					// waypoint valid?
					if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
					{
						AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iWpt, -1));
						break;
					}
				}

				if (pNearestScientist)
				{
					int iWpt;

					//get nearest Scientist point waypoint

					iWpt = WaypointFindNearestGoal(GetGunPosition(), m_pEdict, 3000.0, -1, W_FL_SCIENTIST_POINT, &m_FailedGoals);

					if (iWpt != -1)
					{
						char* szClassnames[1] = { "monster_scientist" };

						edict_t* pSci = UTIL_FindNearestEntity(szClassnames, 1, WaypointOrigin(iWpt), 64.0, true);

						m_fNextUseScientist = gpGlobals->time + RANDOM_FLOAT(10.0, 20.0);

						if (pSci == NULL)
						{
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestScientist));
							AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pNearestScientist));
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestScientist));

							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_USING_SCIENTIST);

							break;
						}
					}
					else
						m_fNextUseScientist = gpGlobals->time + RANDOM_FLOAT(5.0, 10.0);
				}

				if (pNearestBarney)
				{
					int iWpt;

					//get nearest Scientist point waypoint

					iWpt = WaypointFindNearestGoal(GetGunPosition(), m_pEdict, 3000.0, -1, W_FL_BARNEY_POINT, &m_FailedGoals);

					if (iWpt != -1)
					{
						char* szClassnames[2] = { "monster_barney","monster_otis" };

						edict_t* pBarney = UTIL_FindNearestEntity(szClassnames, 2, WaypointOrigin(iWpt), 64.0, true);

						m_fNextUseBarney = gpGlobals->time + RANDOM_FLOAT(10.0, 20.0);

						if (pBarney == NULL)
						{
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestBarney));
							AddTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pNearestBarney));
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestBarney));

							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_USING_BARNEY);

							break;
						}
					}
					else
						m_fNextUseBarney = gpGlobals->time + RANDOM_FLOAT(5.0, 10.0);
				}

				// need health and a health waypoint nearby ?
				if (bNeedHealth)
				{
					int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, 2000.0, -1, W_FL_HEALTH, &m_FailedGoals);

					if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
					{
						AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, NULL, iWpt, -1));
						break;
					}
				}

				if (pNearestScientist)
				{
					//if ( UTIL_EntityHasClassname(pEntity,"monster_scientist") )
					//{
					m_fNextUseScientist = gpGlobals->time + RANDOM_FLOAT(10.0, 20.0);
					//}
				}

				if (pNearestBarney)
				{
					//if ( UTIL_EntityHasClassname(pEntity,"monster_barney") || UTIL_EntityHasClassname(pEntity,"monster_otis") )
					//{
					m_fNextUseScientist = gpGlobals->time + RANDOM_FLOAT(10.0, 20.0);
					//}
				}

				// need armor and batteries/hev charger (armor waypoint) near?
				if (bNeedArmor)
				{
					int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, 2000.0, -1, W_FL_ARMOR, &m_FailedGoals);

					if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
					{
						AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, NULL, iWpt, -1));
						break;
					}
				}

				bRoam = true;

				break;*/
	case MOD_HL_RALLY:
	{
		int iWpt;

		// get to the end
		if (m_iCurrentWaypointIndex != -1)
		{
			if (WaypointFlags(m_iCurrentWaypointIndex) & W_FL_ENDLEVEL)
			{
				iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, H9_WorldSpan(), -1, W_FL_IMPORTANT, &m_FailedGoals);

				if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
				{
					AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iWpt, -1));
					break;
				}
			}
		}

		iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, H9_WorldSpan(), -1, W_FL_ENDLEVEL, &m_FailedGoals);

		if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iWpt, -1));
			break;
		}
	}
	break;
	case MOD_GEARBOX:
	{
		//gBotGlobals.m_bTeamPlay = true; //Required to prevent team shooting in Op4CTF? [APG]RoboCop[CL]

		if (m_bHasFlag)//Important? [APG]RoboCop[CL]
		{
			bRoam = true;
			break;
		}

		int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, H9_WorldSpan(), -1, W_FL_IMPORTANT, &m_FailedGoals);

		if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iWpt, -1));
			break;
		}

		if (pNearestPickupEntity)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestPickupEntity));
			AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pNearestPickupEntity));
			break;
		}

		bRoam = m_Tasks.NoTasksLeft(); //Important in order for bots to keep capping [APG]RoboCop[CL]
		break;
	}
	case MOD_DMC:
		// need health and a health waypoint nearby ?
		if (bNeedHealth)
		{
			int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, 2000.0f, -1, W_FL_HEALTH, &m_FailedGoals);

			if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
			{
				AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iWpt, -1));
				break;
			}
		}
		// something I can pick up?
		if (pNearestPickupEntity)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestPickupEntity));
			AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pNearestPickupEntity));
			break;
		}
		bRoam = true;
		break;
	default:
		bRoam = true;
	}

	//  if ( m_Tasks.NoTasksLeft() )
	//  {
	//      AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,NULL,-1,-1));
	//  }

	// nothing specific I can do... ROAM ... ("rambo"!)
	// If I an roam around...
	if (bRoam)
	{
		// in a squad, follow leader.
		if (m_pSquadLeader)
		{
			AddTask(CBotTask(BOT_TASK_FOLLOW_LEADER, iNewScheduleId));
		}
		else
		{
			//int iIndex;
			m_bLookingForEnemy = false;

			// flip a coin between finding enemy or doing something else constructive (random_long(0,1)
			bool bCheckEnemy = RANDOM_LONG(0, 1) && (!IsGorge() && m_vRememberedPositions.gotPosition());

			if (bCheckEnemy)
			{
				/*if (gBotGlobals.IsMod(MOD_TFC))
				{
					if (m_bHasFlag)
						bCheckEnemy = false;
					else
					{
						switch (pev->playerclass)
						{
						case TFC_CLASS_SNIPER:
							bCheckEnemy = RANDOM_LONG(0, 4) == 0;
							break;
						case TFC_CLASS_ENGINEER:
							if (getSentry() && getSentry()->v.euser1 && UTIL_SentryLevel(getSentry()) < 3)
								bCheckEnemy = false;
							else
								bCheckEnemy = RANDOM_LONG(0, 4) == 0;
							break;
						case TFC_CLASS_SCOUT:
							bCheckEnemy = false;
							break;
						case TFC_CLASS_MEDIC:
							bCheckEnemy = RANDOM_LONG(0, 2) == 0;
							break;
						}
					}
				}*/
			}

			// iIndex determines the enemy position I have stored
			// if -1 it is invalid

			// dont look for enemy positions as a gorge...
			/*if (( gBotGlobals.IsNS() ) && (IsGorge()) )
			iIndex = -1; // make invalid
			else
			iIndex = RANDOM_LONG(0,(int)m_iEnemyPositions) - 1;
			*/
			if (!bCheckEnemy) //iIndex == -1 )
			{
				// mod specific stuff again...
				switch (gBotGlobals.m_iCurrentMod)
				{
					/*case MOD_SVENCOOP:
					{
						int iWpt;

						// Find the end of the level
						iWpt = WaypointFindRandomGoal(m_pEdict, -1, W_FL_ENDLEVEL, &m_FailedGoals);

						bRoam = false;

						if (iWpt != -1)
						{
							// found, go there
							AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iWpt, -1));
						}
						else
							bRoam = true;

						if (bRoam)
						{
							// Try finding a changelevel entity
							edict_t* pChangeLevel;

							pChangeLevel = UTIL_FindEntityByClassname(static_cast<edict_t*>(NULL), "trigger_changelevel");

							if (pChangeLevel)
							{
								if ((iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pChangeLevel), pChangeLevel->v.size.Length(), -1)) != -1)
								{
									if (!m_FailedGoals.IsMember(iWpt))
										AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iWpt, -1));
								}
							}
							else
							{
								// hmm... try...
								// findind something that triggers a game_end entity...

								edict_t* pGameEnd = UTIL_FindEntityByClassname(static_cast<edict_t*>(NULL), "game_end");

								if (pGameEnd)
								{
									const char* szTargetname = STRING(pGameEnd->v.targetname);

									pChangeLevel = UTIL_FindEntityByTarget(static_cast<edict_t*>(NULL), szTargetname);

									if (pChangeLevel)
									{
										if ((iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pChangeLevel), pChangeLevel->v.size.Length(), -1)) != -1)
										{
											if (!m_FailedGoals.IsMember(iWpt))
												AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iWpt, -1));
										}
									}
									else
									{
										pChangeLevel = BotFunc_FindNearestButton(pev->origin, &pGameEnd->v);

										if (pChangeLevel)
										{
											if ((iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pChangeLevel), pChangeLevel->v.size.Length(), -1)) != -1)
											{
												if (!m_FailedGoals.IsMember(iWpt))
													AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, NULL, iWpt, -1));
											}
										}
									}
								}
							}
						}
					}
					break;*/
				case MOD_GEARBOX:
				{
					if (hasFlag())
					{
						// Find the waypoint for the capture point
						int iWpt = WaypointFindNearestGoal(pev->origin, m_pEdict, H9_WorldSpan(), -1, W_FL_RESCUE, &m_FailedGoals);

						bRoam = false;

						if (m_iCurrentWaypointIndex != iWpt && iWpt != -1)
						{
							// Add a task to go to the capture point
							AddTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iWpt, -1));
							return;
						}
					}
				}
				break;
				case MOD_DMC:
				{
					// go for a new weapon
					int iWpt = WaypointFindRandomGoal(m_pEdict, -1, W_FL_WEAPON, &m_FailedGoals);

					if (iWpt != -1)
					{
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
					}
				}
				break;
				case MOD_WW:
				{
					//TODO: Might need to use Op4CTF code for capping [APG]RoboCop[CL]
					// go for a capture point
					int iWpt = WaypointFindRandomGoal(m_pEdict, -1, W_FL_IMPORTANT, &m_FailedGoals);

					bRoam = false;

					if (iWpt != -1)
					{
						// wait for 8 seconds or something for capture
						AddPriorityTask(CBotTask(BOT_TASK_WAIT, iNewScheduleId, nullptr, 0, RANDOM_FLOAT(8.0f, 12.0f)));
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
					}
				}
				break;
				case MOD_HL_DM:
				{
					// go for a new weapon
					int iWpt = WaypointFindRandomGoal(m_pEdict, -1, W_FL_WEAPON, &m_FailedGoals);

					if (iWpt != -1)
					{
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
					}
				}
				break;
				case MOD_BG:
				{
					// go for a capture point
					int iWpt = WaypointFindRandomGoal(m_pEdict, -1, W_FL_ENDLEVEL, &m_FailedGoals);

					bRoam = false;

					if (iWpt != -1)
					{
						// wait for 8 seconds or something for capture
						AddPriorityTask(CBotTask(BOT_TASK_WAIT, iNewScheduleId, nullptr, 0, RANDOM_FLOAT(8.0f, 12.0f)));
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
					}
				}
				break;
				case MOD_NS:
					// marine specific (go to a hive)
					if (IsMarine())
					{
						if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_ABNORMAL_GAME))
						{
							edict_t* pEnt = nullptr;

							while ((pEnt = UTIL_FindEntityByClassname(pEnt, "team_command")) != nullptr)
							{
								if (pEnt->v.team != pev->team)
									break;
							}

							if (pEnt)
							{
								int iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pEnt), REACHABLE_RANGE, -1, false);

								if (iWpt != -1)
								{
									AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
									break;
								}
							}
						}
						else
						{
							// find a random hive

							if (edict_t* pHive = BotFunc_FindRandomEntity("team_hive"))
							{
								int iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pHive), REACHABLE_RANGE, -1, false);

								if (iWpt != -1)
								{
									AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
								}
							}
						}
					}
					else if (IsAlien())  // go to marine spawn and bite some marine ass :P
					{
						if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_ABNORMAL_GAME))
						{
							edict_t* pEnt = nullptr;

							while ((pEnt = UTIL_FindEntityByClassname(pEnt, "team_hive")) != nullptr)
							{
								if (pEnt->v.team != pev->team)
									break;
							}

							if (pEnt)
							{
								int iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(pEnt), REACHABLE_RANGE, -1, false);

								if (iWpt != -1)
								{
									AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
									break;
								}
							}
						}
						else if (gBotGlobals.m_pMarineStart && (!IsGorge() || gBotGlobals.IsCombatMap()) && RANDOM_LONG(0, 100) > 50)
						{
							// goto the marine start to fight some marines...!
							int iWpt = WaypointLocations.NearestWaypoint(EntityOrigin(gBotGlobals.m_pMarineStart), REACHABLE_RANGE, -1, false);

							if (iWpt != -1)
							{
								AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));
								break;
							}
						}
					}

					break;
				default:
					break;
				}

				// Nothing else to do.... at all
				if (m_Tasks.NoTasksLeft())
				{
					// Can I make a squad..?
					bool bCanMakeSquad = !gBotGlobals.IsConfigSettingOn(BOT_CONFIG_DISABLE_BOT_SQUADS) && (m_fLookForSquadTime < gpGlobals->time &&
						//gBotGlobals.m_iCurrentMod != MOD_SVENCOOP &&
						gBotGlobals.m_iCurrentMod != MOD_RC &&
						gBotGlobals.m_iCurrentMod != MOD_RC2 &&
						gBotGlobals.m_iCurrentMod != MOD_BUMPERCARS &&
						gBotGlobals.m_iCurrentMod != MOD_NS &&
						gBotGlobals.m_iCurrentMod != MOD_DMC &&
						gBotGlobals.m_iCurrentMod != MOD_SI &&
						gBotGlobals.m_iCurrentMod != MOD_TS &&
						gBotGlobals.m_iCurrentMod != MOD_WW &&
						gBotGlobals.m_iCurrentMod != MOD_FLF &&
						gBotGlobals.m_iCurrentMod != MOD_GEARBOX);
					//gBotGlobals.m_iCurrentMod != MOD_TFC

				/*if ( gBotGlobals.IsMod(MOD_TFC) )
				{
				// assemble squad on civilian on hunted maps
				if ( gBotGlobals.IsMapType(
		}*/

		// if Natural Selction is the MOD..
					if (bCanMakeSquad && gBotGlobals.IsNS())
					{
						if (IsFade())
						{
							// fades with all abilities always attack
							if (pev->iuser4 & MASK_UPGRADE_11 &&
								pev->iuser4 & MASK_UPGRADE_13 &&
								pev->iuser4 & MASK_UPGRADE_15)
							{
								bCanMakeSquad = false;
							}
						}
						else
						{
							// onos' always attack
							// gorges always defend and build
							bCanMakeSquad = !IsOnos() && !IsGorge();
						}
					}

					if (bCanMakeSquad)
					{
						// Get bot to look for other players to group
						AddTask(CBotTask(BOT_TASK_ASSEMBLE_SQUAD, iNewScheduleId));
						m_fLookForSquadTime = gpGlobals->time + RANDOM_FLOAT(10.0f, 20.0f);
					}
					else
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, -1, -1));
				}
			}
			// Check a remembered position
			else //if ( m_iEnemyPositions > 0 )
			{
				Vector vPos;
				CRememberPosition* position = m_vRememberedPositions.getNewest();
				vPos = position->getVector();
				Vector vSpottedOrigin = vPos;

				int iWpt = WaypointLocations.NearestWaypoint(vPos, REACHABLE_RANGE, -1);

				if (iWpt == -1)
				{
					vPos = position->getVisibleOrigin();
					iWpt = WaypointLocations.NearestWaypoint(vPos, REACHABLE_RANGE, -1);
				}

				if (iWpt != -1)
				{
					bool bNormal = true;
					// saw a sentry at this point
					// throw a gren at it from a safe point and attack
					if (position->hasFlags(BOT_REMEMBER_SENTRY))
					{
						//killSentry(position->getEntity());
						// Find nearest cover waypoint to vPOS and from vPOS location
						int iCoverWpt = WaypointLocations.GetCoverWaypoint(vPos, vPos, &m_FailedGoals);

						if (iCoverWpt != -1)
						{
							AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iCoverWpt, -1));
							AddTask(CBotTask(BOT_TASK_THROW_GRENADE, iNewScheduleId, nullptr, 0, 0, vPos));

							if (position->getEntity())
								AddTask(CBotTask(BOT_TASK_NORMAL_ATTACK, iNewScheduleId, position->getEntity()));

							bNormal = false;
						}
					}

					if (bNormal && !m_FailedGoals.IsMember(iWpt))
					{
						// find most recent spot

						if (vSpottedOrigin != vPos)
						{
							AddPriorityTask(CBotTask(BOT_TASK_WAIT_AND_FACE_VECTOR, iNewScheduleId, nullptr, 0, 1.0f, vSpottedOrigin));
						}

						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, iWpt, -1));

						m_bLookingForEnemy = true;

						///////// pre-lim
						/*if ( pev->playerclass == TFC_CLASS_ENGINEER )
						{
						AddTask(CBotTask(BOT_TASK_BUILD_SENTRY));
					}*/
					///////////
					}
				}

				/*
				// Look for a place where we saw an enemy last...
				int iWpt = WaypointLocations.NearestWaypoint(m_vEnemyPositions[iIndex].GetVector(),REACHABLE_RANGE,-1);
				int i = 0;

				  if ( iWpt != -1 )
				  {
				  if ( !m_FailedGoals.IsMember(iWpt) )
				  {
				  AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,iNewScheduleId,NULL,iWpt,-1));
				  m_bLookingForEnemy = true;
				  }
				  }

					i = iIndex;

					  // Remove this position from the list so we dont
					  // keep returning to the same places
					  m_vEnemyPositions[i].SetVector(Vector(0,0,0));

						// so we dont go out bounds of array here
						m_iEnemyPositions--;

						  // moving them down a slot
						  while ( i < m_iEnemyPositions )
						  {
						  m_vEnemyPositions[i].SetVector(m_vEnemyPositions[i+1].GetVector());
						  i++;
						  }

							// free the rest
							while ( i < MAX_REMEMBER_POSITIONS )
				m_vEnemyPositions[i++].SetVector(Vector(0,0,0));*/
			}

			// totally lost now...
			if (m_Tasks.NoTasksLeft())
			{
				// go anywhere, i don't care!
				AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, -1, -1));
			}

			if (m_bLookingForEnemy)
			{
				// Have a look for an enemy there since we are going to an enemy position
				AddTask(CBotTask(BOT_TASK_SEARCH_FOR_ENEMY, iNewScheduleId));

				if (gBotGlobals.IsNS())
				{
					if (IsMarine() && HasWeapon(static_cast<int>(NSWeapon::MINE)))
						AddTask(CBotTask(BOT_TASK_DEPLOY_MINES, iNewScheduleId, nullptr, 0, 0, Vector(0, 0, 0), 10.0f));
				}
				/*else if (gBotGlobals.IsMod(MOD_TFC))
				{
					if (!m_bPlacedPipes && pev->playerclass == TFC_CLASS_DEMOMAN)
					{
						AddTask(CBotTask(BOT_TASK_TFC_PLACE_PIPES, iNewScheduleId, NULL, 0, 0, vPos));
					}
				}*/
			}
		}

		if (IsGorge() && hasWeb())
			AddTask(CBotTask(BOT_TASK_WEB, iNewScheduleId)); // do a little webbing
	}
	// End bLookForNewTasks
}

bool CBot::UpdateVisibles()
//
// Update the bots visible list with the entities it can see
//
{
	unsigned char* pvs;
	unsigned char* pas;

	Vector vOrigin;

	//
	// static variables for concurrency
	//

	static edict_t* pNearestBuildable = nullptr;
	static float fNearestBuildableDist = 0;

	// Lots of stuff for quick bot reactions

	static float fDistance = 0.0f;
	static float fPlayerAvoidDist = 0.0f;
	static bool bLookForBuildable = false;

	static edict_t* pNearestResourceFountain = nullptr;
	static float fNearestResourceFountainDist = 0.0f;

	static edict_t* pNearestBuildEdict = nullptr;
	static float fNearestBuildPositionDist = 0.0f;

	static int iToBuild = 0;
	static int iBestStructureToBuild = 0;
	static edict_t* pTeleporter = nullptr;
	//float fNearestTeleporter = 0.0f;

	//bool bIsTFC = gBotGlobals.IsMod(MOD_TFC);
	const bool bIsNS = gBotGlobals.IsNS();
	const bool bIsGorge = bIsNS && IsGorge();
	bool bSeeLeader = false;
	//edict_t* pNearestSentry = nullptr;
	//float fNearestSentry = 0;
	// dont go back to leader if checking out hive / structure
	const bool bNeedToFollowLeader = !m_Tasks.HasTask(BOT_TASK_FOLLOW_LEADER) && m_pSquadLeader &&
		!m_Tasks.HasSchedule(BOT_SCHED_NS_CHECK_HIVE) &&
		!m_Tasks.HasSchedule(BOT_SCHED_NS_CHECK_STRUCTURE);

	static edict_t* pNearestHive = nullptr;
	static float fNearestHiveDist = 0;
	int iNeededmetal = 0;

	// used for setting up engine visibility
	pvs = nullptr;
	pas = nullptr;

	bool bWorkEnemyCosts = false;

	// initialise

	// only build if not currently trying to build
	// [update each time]
	bLookForBuildable = !m_Tasks.HasSchedule(BOT_SCHED_BUILD) &&
		(
			(bIsGorge || IsMarine()) && gBotGlobals.IsNS()
			&& m_fLookForBuildableTime < gpGlobals->time);

	// Trying to do a bit of the list each frame so keep info until we've
	// searched everything...

	// Bot restarting visible check from beginning of entity list
	if (m_iVisUpdateRevs == 0)
	{
		// free all the objects in the current visible list.
		//m_stBotVisibles.Destroy();
		m_iVisUpdateRevs = 1; // start from 1
		fDistance = 0.0f;
		m_pAvoidEntity = nullptr;

		fPlayerAvoidDist = pev->size.Length2D() * 3;

		// Remove conditions related to seeing.
		RemoveCondition(BOT_CONDITION_SEE_ENEMY);
		RemoveCondition(BOT_CONDITION_SEE_ENEMY_HEAD);

		pNearestBuildable = nullptr;
		fNearestBuildableDist = 0.0f;

		pNearestResourceFountain = nullptr;
		fNearestResourceFountainDist = 0.0f;

		pNearestBuildEdict = nullptr;
		fNearestBuildPositionDist = 0.0f;

		pNearestHive = nullptr;
		fNearestHiveDist = 0.0f;

		pTeleporter = nullptr;

		iToBuild = 0;
		iBestStructureToBuild = 0;

		if (bLookForBuildable)
			m_fLookForBuildableTime = gpGlobals->time + 1.0f;

		TraceResult tr;

		UTIL_MakeVectors(pev->v_angle);

		const Vector v_src = GetGunPosition();

		UTIL_TraceLine(v_src, v_src + gpGlobals->v_forward * 768, dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

		m_fDistanceFromWall = (tr.vecEndPos - v_src).Length();

		bWorkEnemyCosts = true;

		clearEnemyCosts();
	}

	m_CurrentTask = m_Tasks.CurrentTask();

	if (bIsNS)
	{
		// If NS, is a marine and standing on an infantry portal, move
		// out of its way, marines will spawn here...
		if (IsMarine() && pev->groundentity)
		{
			if (pev->groundentity->v.iuser3 == AVH_USER3_INFANTRYPORTAL)
				m_pAvoidEntity = pev->groundentity;
		}
	}

	// Setup the bots visibility, for quick vis checking
	(*gFunctionTable.pfnSetupVisibility)(nullptr, m_pEdict, &pvs, &pas);

	// the maximum entity index we will look at this run
	int iMax = m_iVisUpdateRevs + m_Profile.m_iVisionRevs;//gBotGlobals.m_iMaxVisUpdateRevs;

	// if it's bigger than the max allowed then cap it.
	iMax = std::min(iMax, gpGlobals->maxEntities);

	// quick access to pev
	bool bFinished = false;
	//return true;

	CRememberPosition* pos = m_vRememberedPositions.positionNearest(m_vGoalOrigin.GetVector(), pev->origin);

	if (pos != nullptr)
	{
		// quick visible checking
		//pvs = ENGINE_SET_PVS ( (float *)&(pos->getVector()) ); // No longer required? [APG]RoboCop[CL]

		if (ENGINE_CHECK_VISIBILITY(m_pEdict, pvs))
		{
			m_vNearestRememberPoint.SetVector(pos->getVector());
			m_bNearestRememberPointVisible = true;
		}

		//m_bNearestRememberPointVisible = false;
	}
	else
	{
		m_bNearestRememberPointVisible = false;
	}

	// search through the entities we want
	for (int i = m_iVisUpdateRevs; i <= iMax; i++)
	{
		edict_t* pEntity = INDEXENT(i);

		if (!pEntity)
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}
		if (pEntity->free)
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}

		if (FNullEnt(pEntity))
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}
		// it's invisible?
		if (pEntity->v.effects & EF_NODRAW)
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}

		vOrigin = EntityOrigin(pEntity);

		fDistance = DistanceFrom(vOrigin);

		if (fDistance > BOT_VIEW_DISTANCE)
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}

		bool bCheckInFOV = true;

		if (bIsGorge)
		{
			// make gorges always see hive
			bCheckInFOV = pEntity->v.iuser3 != AVH_USER3_HIVE;
		}
		else if (bIsNS && pEntity->v.iuser3 == AVH_USER3_BREAKABLE)
			bCheckInFOV = false;

		if (bCheckInFOV)
		{
			// use FInViewCone to check if the object in the view cone
			if (!FInViewCone(&vOrigin))
			{
				m_pVisibles->setVisible(i, false);
				continue;
			}
		}

		// quick visible checking
		pvs = ENGINE_SET_PVS(reinterpret_cast<float*>(&vOrigin));

		if (!ENGINE_CHECK_VISIBILITY(m_pEdict, pvs))
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}

		// Use the bots vision to advantage
		// and add the structures it sees in NS to the hivemind
		if (bIsNS && EntityIsAlienStruct(pEntity))
			gBotGlobals.m_HiveMind.AddStructure(pEntity, i);

		// finally run a traceline
		if (!FVisibleAgain(pEntity, i))
		{
			m_pVisibles->setVisible(i, false);
			continue;
		}

		// I see my enemy
		if (pEntity == m_pEnemy)
		{
			// update the condition
			UpdateCondition(BOT_CONDITION_SEE_ENEMY);
		}

		// (its distance is asked of the thing itself: the number kept here was the last bot's that looked, CHANGE 56)
		if ((!m_pAvoidEntity || fDistance < DistanceFromEdict(m_pAvoidEntity)) && !(m_iCurrentWaypointFlags & W_FL_JUMP))
		{
			if (CanAvoid(pEntity, fDistance, fPlayerAvoidDist) && m_fAvoidTime < gpGlobals->time)
			{
				// something to avoid walking into
				m_pAvoidEntity = pEntity;
			}
		}

		// Only search for things to do in this function if bot already has a task
		// if it doesnt have a task it will check when tasks are empty anyway
		if (m_CurrentTask && bLookForBuildable)
		{
			// update entity pev in here, not used elsewhere
			const entvars_t* pEntitypev = &pEntity->v;

			if (CanBuild(pEntity, &iNeededmetal))
			{
				if (!pNearestBuildable || fDistance < fNearestBuildableDist)
				{
					fNearestBuildableDist = fDistance;
					pNearestBuildable = pEntity;
				}
			}
			// don't build in combat map, man
			else if (bIsGorge && !gBotGlobals.IsCombatMap())
			{
				// Check buildings I see
				if (m_fNextBuildTime < gpGlobals->time && (!pNearestBuildEdict || fDistance < fNearestBuildPositionDist))
				{
					iToBuild = BotFunc_GetStructureForGorgeBuild(pev, &pEntity->v);

					if (iToBuild)
					{
						iBestStructureToBuild = iToBuild;
						pNearestBuildEdict = pEntity;
						fNearestBuildPositionDist = fDistance;
					}
				}

				if (pEntitypev->iuser3 == AVH_USER3_HIVE && (!pNearestHive || fDistance < fNearestHiveDist))
				{
					pNearestHive = pEntity;
					fNearestHiveDist = fDistance;
				}

				if (pEntity->v.iuser3 == AVH_USER3_FUNC_RESOURCE && (!pNearestResourceFountain || fDistance < fNearestResourceFountainDist))
				{
					if (!HasVisitedResourceTower(pEntity))
					{
						pNearestResourceFountain = pEntity;
						fNearestResourceFountainDist = fDistance;
					}
				}
			}
			else if (IsMarine() && !gBotGlobals.IsCombatMap() && gBotGlobals.IsConfigSettingOn(BOT_CONFIG_WAIT_AT_RESOURCES))
			{
				if (pEntity->v.iuser3 == AVH_USER3_FUNC_RESOURCE && (!pNearestResourceFountain || fDistance < fNearestResourceFountainDist))
				{
					pNearestResourceFountain = pEntity;
					fNearestResourceFountainDist = fDistance;
				}
			}
		}

		/*if (bIsTFC)
		{
			// if I see the flag then pick it up.
			if (gBotGlobals.TFC_IsAvailableFlag(pEntity, pev->team))
			{
				m_seenFlagPos.SetVector(EntityOrigin(pEntity));

				if (!m_Tasks.HasSchedule(BOT_SCHED_PICKUP_FLAG))
				{
					int iScheduleId = m_Tasks.GetNewScheduleId();

					AddPriorityTask(CBotTask(BOT_TASK_PICKUP_ITEM, iScheduleId, pEntity));
					AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iScheduleId, pEntity));

					m_Tasks.GiveSchedIdDescription(iScheduleId, BOT_SCHED_PICKUP_FLAG);
					m_Tasks.SetTimeToCompleteSchedule(iScheduleId, RANDOM_FLOAT(15.0, 30.0));
				}
			}
			else if (!m_bHasFlag && std::strcmp(STRING(pEntity->v.classname), "building_teleporter") == 0 && !m_Tasks.HasTask(BOT_TASK_USE_TELEPORTER))
			{
				if (pEntity->v.iuser1 == 1 && pEntity->v.euser1)
				{
					if (DistanceFrom(pEntity->v.origin) < DistanceFrom(pEntity->v.euser1->v.origin))
					{
						if (!m_vGoalOrigin.IsVectorSet() || (pEntity->v.euser1->v.origin - m_vGoalOrigin.GetVector()).Length() + 256.0 < (pev->origin - m_vGoalOrigin.GetVector()).Length())
						{
							if (!pTeleporter || fDistance < fNearestTeleporter)
							{
								if (!hasUsedTeleporter(pTeleporter))
								{
									if (!UTIL_PlayerStandingOnEntity(pTeleporter, m_iTeam, m_pEdict))
									{
										if (pev->team == gBotGlobals.TFC_getTeamViaColorMap(pEntity))
										{
											fNearestTeleporter = fDistance;
											pTeleporter = pEntity;
										}
									}
								}
							}
						}
					}
				}
			}

			if (pev->playerclass != TFC_CLASS_ENGINEER)
			{
				if (gBotGlobals.TFC_getTeamViaColorMap(pEntity) == pev->team) || ((pev->playerclass == TFC_CLASS_SPY) && m_bIsDisguised ) )
				{
					if (FStrEq(STRING(pEntity->v.classname), "building_sentrygun_base"))
					{
						if (!pNearestSentry || fDistance < fNearestSentry)
						{
							pNearestSentry = pEntity;
							fNearestSentry = fDistance;
						}
					}
				}
			}
		}*/

		// Update the fact that I saw my squad leader
		if (!bSeeLeader && m_pSquadLeader == pEntity)
			bSeeLeader = true;

		m_pVisibles->setVisible(i, true);

		//m_stBotVisibles.Push(pEntity);

		if (bWorkEnemyCosts)
			workEnemyCosts(pEntity, vOrigin, fDistance);
	}

	// Update the start of the entitiy list check for next run
	if (iMax >= gpGlobals->maxEntities)
	{
		m_iVisUpdateRevs = 0;
		bFinished = true;
	}
	else
		m_iVisUpdateRevs = iMax + 1;

	//int iNumResourceTowers = UTIL_CountEntities("alienresourcetower");

	// possible tasks we found by seeing stuff
	if (bLookForBuildable && !gBotGlobals.IsCombatMap())
	{
		if (gBotGlobals.IsNS())
		{
			CActionUtilities actions;

			const int iNumResourceFountains = UTIL_CountEntities("func_resource");
			const int iNumAlienResourceTowers = UTIL_CountEntities("alienresourcetower");

			float fNumResourceTowers = 1.0f;

			if (iNumResourceFountains > 0)
				fNumResourceTowers = 1.0f - static_cast<float>(iNumAlienResourceTowers) / static_cast<float>(iNumResourceFountains);

			/*
			gBotGlobals.m_fHiveImportance = 1.0f;
			gBotGlobals.m_fResTowerImportance = 0.7f;
			gBotGlobals.m_fHealingImportance = 0.75f;
			gBotGlobals.m_fStructureBuildingImportance = 0.4f;
			gBotGlobals.m_fRefillStructureImportance = 0.5f;
			*/
			//-au1

			float fHiveResources = static_cast<float>(m_iResources) / NS_HIVE_RESOURCES;
			float fStructResources = static_cast<float>(m_iResources) / (NS_DEFENSE_CHAMBER_RESOURCES * 2);
			float fResTowerResources = static_cast<float>(m_iResources) / NS_RESOURCE_TOWER_RESOURCES;
			float fBuildableHealth = 0.0f;

			fStructResources = std::min(fStructResources, 1.0f);

			fStructResources *= gBotGlobals.m_fStructureBuildingImportance;//0.4f;

			fResTowerResources = std::min(fResTowerResources, 1.0f);

			fResTowerResources *= fNumResourceTowers * gBotGlobals.m_fResTowerImportance;//0.6;//0.75f;

			fHiveResources = std::min(fHiveResources, 1.0f);

			fHiveResources *= gBotGlobals.m_fHiveImportance;

			if (pNearestBuildable)
				fBuildableHealth = 1.0f - pNearestBuildable->v.fuser1 / 1000;

			fBuildableHealth *= gBotGlobals.m_fRefillStructureImportance;

			actions.add(BOT_CAN_BUILD_HIVE, iNumAlienResourceTowers && !gBotGlobals.IsCombatMap() && bIsGorge && pNearestHive && UTIL_CanBuildHive(&pNearestHive->v), fHiveResources);
			actions.add(BOT_CAN_REFILL_STRUCT, !gBotGlobals.IsCombatMap() && pNearestBuildable != nullptr, fBuildableHealth);
			actions.add(BOT_CAN_BUILD_STRUCT, iNumAlienResourceTowers && !gBotGlobals.IsCombatMap() && bIsGorge && iBestStructureToBuild, fStructResources);
			actions.add(BOT_CAN_BUILD_RESOURCE, !gBotGlobals.IsCombatMap() && bIsGorge && pNearestResourceFountain, fResTowerResources);

			const eCanDoStuff action = actions.getBestAction();
			/*
						dataUnconstArray<eCanDoStuff> iThingsICanDo;

						if ( bIsGorge && pNearestHive )
						{
							if ( UTIL_CanBuildHive(&pNearestHive->v) )
							{
								iThingsICanDo.Add(BOT_CAN_BUILD_HIVE);
							}
							//see if hive is undefended...
						}

						if ( pNearestBuildable )
						{
							iThingsICanDo.Add(BOT_CAN_REFILL_STRUCT);
							//m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId,60.0);
						}
						else if ( bIsGorge )
						{
							//			if ( iNumResourceTowers >= 2 )
							//			{
							if ( iBestStructureToBuild != 0 )
							{
								iThingsICanDo.Add(BOT_CAN_BUILD_STRUCT);
							}
							//			}

							if ( pNearestResourceFountain )
							{
								if ( !UTIL_FuncResourceIsOccupied(pNearestResourceFountain) )
								{
									iThingsICanDo.Add(BOT_CAN_BUILD_RESOURCE);
								}
							}
						}

						if ( !iThingsICanDo.IsEmpty() )
						{*/
			const int iNewScheduleId = m_Tasks.GetNewScheduleId();

			switch (action)// iThingsICanDo.Random() )
			{
			case BOT_CAN_BUILD_HIVE:
				AddTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_HIVE_RESOURCES));
				AddTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, pNearestHive, ALIEN_BUILD_HIVE));

				m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
				m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(55.0f, 65.0f));
				break;
			case BOT_CAN_BUILD_RESOURCE:
				AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestResourceFountain, NS_RESOURCE_TOWER_RESOURCES));
				AddTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_RESOURCE_TOWER_RESOURCES));
				AddTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, pNearestResourceFountain, ALIEN_BUILD_RESOURCES));

				m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
				break;
			case BOT_CAN_REFILL_STRUCT: // already built but needs health
				m_Tasks.AddTaskToFront(CBotTask(BOT_TASK_BUILD, iNewScheduleId, pNearestBuildable));
				m_Tasks.AddTaskToFront(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestBuildable));
				m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
				break;
			case BOT_CAN_BUILD_STRUCT:
				if (fNearestBuildPositionDist < 85) // too close
				{
					// avoid the object first
					AddPriorityTask(CBotTask(BOT_TASK_AVOID_OBJECT, iNewScheduleId, pNearestBuildEdict, 0, 2.0f));
				}

				AddPriorityTask(CBotTask(BOT_TASK_BUILD_ALIEN_STRUCTURE, iNewScheduleId, nullptr, iBestStructureToBuild));

				switch (iBestStructureToBuild)
				{
				case ALIEN_BUILD_OFFENSE_CHAMBER:
					AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_OFFENSE_CHAMBER_RESOURCES));
					break;
				case ALIEN_BUILD_DEFENSE_CHAMBER:
					AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_DEFENSE_CHAMBER_RESOURCES));
					break;
				case ALIEN_BUILD_SENSORY_CHAMBER:
					AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_SENSORY_CHAMBER_RESOURCES));
					break;
				case ALIEN_BUILD_MOVEMENT_CHAMBER:
					AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCES, iNewScheduleId, nullptr, NS_MOVEMENT_CHAMBER_RESOURCES));
				}

				m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_BUILD);
				m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(55.0f, 65.0f));
				break;
			default:
				if (!EntityIsCommander(nullptr) && pNearestResourceFountain && IsMarine() && !gBotGlobals.IsCombatMap() && gBotGlobals.IsConfigSettingOn(BOT_CONFIG_WAIT_AT_RESOURCES))
				{
					if (!UTIL_FuncResourceIsOccupied(pNearestResourceFountain) && !m_Tasks.HasTask(BOT_TASK_WAIT_FOR_RESOURCE_TOWER_BUILD))
					{
						//AddPriorityTask(CBotTask(BOT_TASK_IMPULSE,iNewScheduleId,NULL,(int)ORDER_REQUEST));
						AddPriorityTask(CBotTask(BOT_TASK_WAIT_FOR_RESOURCE_TOWER_BUILD, iNewScheduleId, pNearestResourceFountain));
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestResourceFountain));
					}
				}
			}
			/*	}

				// Free memory used
				iThingsICanDo.Clear();*/
		}
		/*else if (gBotGlobals.IsMod(MOD_TFC))
		{
			if (!m_bHasFlag && pev->playerclass == TFC_CLASS_ENGINEER)
			{
				if (pNearestBuildable && !m_Tasks.HasTask(BOT_TASK_TFC_REPAIR_BUILDABLE))
				{
					int iNewScheduleId = m_Tasks.GetNewScheduleId();

					AddPriorityTask(CBotTask(BOT_TASK_TFC_REPAIR_BUILDABLE, iNewScheduleId, pNearestBuildable));
					AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pNearestBuildable));

					CBotWeapon* pSpanner = m_Weapons.GetWeapon(TF_WEAPON_SPANNER);

					if (pSpanner && pSpanner->PrimaryAmmo() < iNeededmetal)
						NeedMetal(false, true, iNewScheduleId);
				}
			}
		}*/
	}

	// Ohh... can I see my squad leader and I lost sight of him earlier
	// begin to follow him again.
	if (bSeeLeader && bNeedToFollowLeader)
	{
		// make sure he didn't suddenly turn against him
		if (!IsEnemy(m_pSquadLeader))
		{
			AddPriorityTask(CBotTask(BOT_TASK_FOLLOW_LEADER, m_Tasks.GetNewScheduleId(), m_pSquadLeader));

			// re-say "in position" when he gets back in position of the squad
			m_bSaidInPosition = false;
		}
	}

	if (pTeleporter)
	{
		const int iSched = m_Tasks.GetNewScheduleId();

		AddPriorityTask(CBotTask(BOT_TASK_USE_TELEPORTER, iSched, pTeleporter->v.euser1, reinterpret_cast<int>(pTeleporter), 0,
			pTeleporter->v.origin));
		AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iSched, pTeleporter));

		m_Tasks.SetTimeToCompleteSchedule(iSched, 15.0f);
	}

	/*if (pNearestSentry && !m_Tasks.HasTask(BOT_TASK_TFC_DISCARD))
	{
		AddPriorityTask(CBotTask(BOT_TASK_TFC_DISCARD, 0, nullptr, 0, 0, pNearestSentry->v.origin));
	}*/

	return bFinished;
}

bool CBot::CanAvoid(edict_t* pEntity, const float fDistanceToEntity, const float fAvoidDistance) const
// return
{
	char* szClassname;

	assert(pEntity != NULL);

	// if the bot is walking along a func_wall or something, ignore it.
	if (pev->groundentity == pEntity)
		return false;

	// Reliability checking...
	if (pEntity == nullptr)
		return false;
	// dont avoid yourself!
	if (pEntity == m_pEdict)
		return false;
	// cant see it...
	if (pEntity->v.effects & EF_NODRAW)
		return false;
	if (m_stSquad)
	{
		// dont avoid squad members
		if (m_stSquad->IsMember(pEntity))
		{
			return false;
		}
	}
	if (pEntity == m_pEnemy && m_pCurrentWeapon && m_pCurrentWeapon->IsMelee())
	{
		// trying to melee an enemy (Don't avoid, I want to hit it, man!)
		return false;
	}

	szClassname = const_cast<char*>(STRING(pEntity->v.classname));

	//bool bIsSvenCoop = gBotGlobals.IsMod(MOD_SVENCOOP);
	// check for grenades.

	if (gBotGlobals.IsMod(MOD_HL_DM))
	{
		//	if ( bIsSvenCoop )
		//	{
				//if ( pEntity->v.movetype != MOVETYPE_WALK ) // ? ?why was this here?
				//{
				//bool bAvoid = true;

				// NOT a weapon or ammo (strncmp will return -1 or 1)... save time!
		if (std::strncmp(szClassname, "weapon_", 7) != 0 &&
			std::strncmp(szClassname, "ammo_", 5) != 0)
		{
			// oh crap, a grenade!
			if (UTIL_IsGrenadeRocket(pEntity))//std::strstr(szClassname,"grenade") != NULL )
			{
				if (fDistanceToEntity > 512.0f)
					return false;

				TraceResult tr;

				UTIL_TraceLine(pEntity->v.origin, pEntity->v.origin + pEntity->v.velocity * 3 - Vector(0, 0, 200), ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

				if (DistanceFrom(tr.vecEndPos) < EXPLODE_RADIUS)
				{
					if (/*bIsSvenCoop &&*/pEntity->v.owner)
					{
						// Dont avoid a grenade if a player threw it (doesnt work?!)
						return pEntity->v.owner == m_pEdict || !(pEntity->v.owner->v.flags & FL_CLIENT);
					}
				}

				return true;
			}
		}
		//}
	//}

	// NOT a weapon or ammo (strncmp will return -1 or 1)
		if (std::strncmp(szClassname, "rpg_rocket", 10) != 0)
		{
			if (BotFunc_EntityIsMoving(&pEntity->v))
			{
				// rocket coming this way?
				if (DistanceFrom(pEntity->v.origin + pEntity->v.velocity * DistanceFromEdict(pEntity)) < EXPLODE_RADIUS)
				{
					if (/*bIsSvenCoop &&*/ pEntity->v.owner)
					{
						// Dont avoid a grenade if a player threw it (doesnt work?!)
						return (pEntity->v.owner->v.flags & FL_CLIENT) != FL_CLIENT;
					}

					return true;
				}
			}
		}
		//}
	}
	// Too far from me
	if (fDistanceToEntity > fAvoidDistance)
		return false;

	// dont avoid on a ladder
	if (IsOnLadder())
		return false;
	if (m_iCurrentWaypointFlags & W_FL_LADDER)
		return false;

	if (m_CurrentTask)
	{
		if (pEntity == m_CurrentTask->TaskEdict())
			return false;
	}

	// MOD specific...

	// bumper cars stuff atm.
	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_BUMPERCARS:
	{
		// hurts and crashes.. TRY to avoid them
		if (std::strncmp("trigger_", szClassname, 8) == 0)
		{
			// if classname is "crash" or "hurt"...
			if (std::strcmp("crash", &szClassname[8]) == 0 ||
				std::strcmp("hurt", &szClassname[8]) == 0) {
				return true;
			}
		}
	}
	break;
	case MOD_TS:
		/*case MOD_TFC:
		{
			if (UTIL_IsGrenadeRocket(pEntity))//std::strstr(szClassname,"grenade") )
				return true;
		}
		break;*/
	default:
		break;
	}

	//  is the entity solid or not?
	if (pEntity->v.solid == SOLID_NOT)
		return false;
	// not solid again, can walk through it
	if (pEntity->v.solid == SOLID_TRIGGER)
		return false;

	if (std::strncmp(szClassname, "func_door", 9) == 0)
		return false; // we want to walk INTO doors

	if (pEntity->v.flags & FL_WORLDBRUSH)
	{
		if (m_iCurrentWaypointIndex != -1)
		{
			if (WaypointDistance(EntityOrigin(pEntity), m_iCurrentWaypointIndex) < 100)
			{
				return false;
			}
		}

		const Vector vEntOrigin = EntityOrigin(pEntity);
		// only if in front of me
		return DotProductFromOrigin(&vEntOrigin) > 0.9f;
	}

	return true;
}

void CBot::BotSquadLeaderThink()
// what does a bot want to do when leading
// a squad.. hmm.
{
	if (m_CurrentTask)
	{
		// get task
		switch (m_CurrentTask->Task())
		{
			// listening to sound
		case BOT_TASK_LISTEN_TO_SOUND:
		{
			edict_t* pEntity = m_CurrentTask->TaskEdict();

			if (pEntity && IsEnemy(pEntity))
			{
				// go stealth
				m_stSquad->ChangeFormation(SQUAD_FORM_VEE);
				//m_stSquad->SetCombatType(COMBAT_STEALTH);
			}
		}
		break;
		default:
			break;
		}
	}
	return;
}
/*
float CBot :: timeToPositionCrossHair ( Vector vTarget )
{
	float a;
	float b;
	float A;
	float W;

	UTIL_MakeVectors(pev->v_angle);

	Vector ideal_aim = vTarget - GetGunPosition();

	Vector angles = UTIL_VecToAngles(ideal_aim);

	UTIL_MakeVectors();

	a = m_fReactionTime;
	b = 0.96;
	A = Length2D()

	float MT = a + (b*log((2*A)/W));

	return MT;
}*/

Vector CBot::GetAimVector(const edict_t* pBotEnemy)
//
// Get the vector we want to aim at to attack the enemy
//
{
	Vector vEnemyOrigin;
	bool bMechRocket = false;
	bool bExposed = false;   // it aims at somebody in a vehicle or at a tower's gun (CHANGE 61)

	if (/*gBotGlobals.IsMod(MOD_SVENCOOP) &&*/ gBotGlobals.IsMod(MOD_GEARBOX) && pBotEnemy->v.flags & FL_MONSTER)
	{
		// shoot cockpit of the osprey

		//if (HasCondition(BOT_CONDITION_ENEMY_IS_OSPREY))
		//	vEnemyOrigin = pBotEnemy->v.origin + pBotEnemy->v.view_ofs;

		if (!HasCondition(BOT_CONDITION_SEE_ENEMY_BODY) && HasCondition(BOT_CONDITION_SEE_ENEMY_HEAD))
			vEnemyOrigin = pBotEnemy->v.origin + pBotEnemy->v.view_ofs;
		else if (HasCondition(BOT_CONDITION_SEE_ENEMY_HEAD))
		{
			vEnemyOrigin = pBotEnemy->v.origin + pBotEnemy->v.view_ofs;
			vEnemyOrigin.z -= pBotEnemy->v.size.z * 0.1f;
		}
		else
			vEnemyOrigin = pBotEnemy->v.origin + pBotEnemy->v.view_ofs / 2;

		if (IsCurrentWeapon(static_cast<int>(GearboxWeapon::RPG)))
		{
			UTIL_MakeVectors(pev->v_angle);

			vEnemyOrigin = vEnemyOrigin + pBotEnemy->v.velocity / 2 + gpGlobals->v_forward * RANDOM_FLOAT(0, 16);
		}
	}
	/*else if (gBotGlobals.IsMod(MOD_TFC) && (pev->playerclass == TFC_CLASS_SOLDIER && IsCurrentWeapon(TF_WEAPON_RPG) || pev->playerclass == TFC_CLASS_PYRO && IsCurrentWeapon(TF_WEAPON_IC) || pev->playerclass == TFC_CLASS_DEMOMAN && IsCurrentWeapon(TF_WEAPON_GL)))
	{
		vEnemyOrigin = pBotEnemy->v.origin - Vector(0, 0, pBotEnemy->v.size.z / 4);
		vEnemyOrigin = vEnemyOrigin + pBotEnemy->v.velocity / 2;//( (DistanceFromEdict(pBotEnemy)/RANDOM_FLOAT(400.0,500.0))*(pBotEnemy->v.velocity));
	}*/
	else
	{
		vEnemyOrigin = EntityOrigin(pBotEnemy);

		// Strategy (CHANGE 60, 61): with anything but a rocket, whoever of the vehicle's or the tower's people is not behind steel
		Vector vGunner;

		if (gBotGlobals.IsMod(MOD_TS) && StratOn() && !MechAimsRocket(pBotEnemy) && StratGunnerAt(const_cast<edict_t*>(pBotEnemy), GetGunPosition(), m_pEdict, vGunner))
		{
			vEnemyOrigin = vGunner;
			bExposed = true;
		}
	}

	switch (gBotGlobals.m_iCurrentMod)
	{
		//case MOD_TFC:
		//	break;
		//case MOD_SVENCOOP:
	case MOD_RC:
	case MOD_RC2:
		if (m_pCurrentWeapon)
		{
			if (m_pCurrentWeapon->GetID() == VALVE_WEAPON_HANDGRENADE)
			{
				const float zComp = (vEnemyOrigin.z - pev->origin.z) / 2;
				vEnemyOrigin = EntityOrigin(pBotEnemy);
				vEnemyOrigin = vEnemyOrigin + (vEnemyOrigin - pev->origin).Length() / 320 * pBotEnemy->v.velocity;
				vEnemyOrigin.z += zComp;

				// higher than jump distance
				// jump to throw grenade higher
				if (zComp > MAX_JUMP_HEIGHT)
				{
					Jump();
				}
			}
		}
		break;
	case MOD_DMC:
		if (m_pCurrentWeapon)
		{
			// aim at feet
			if (m_pCurrentWeapon->GetID() == static_cast<int>(DMCWeapon::ROCKET1))
			{
				TraceResult tr;

				const float fFootZ = vEnemyOrigin.z - pBotEnemy->v.size.z / 2 + 1.0f;

				UTIL_TraceLine(GetGunPosition(), Vector(vEnemyOrigin.x, vEnemyOrigin.y, fFootZ), ignore_monsters, m_pEdict, &tr);

				if (tr.flFraction >= 1.0f)
					vEnemyOrigin.z = fFootZ;
			}
		}
		break;
	case MOD_NS:
		break;
	case MOD_TS:
		// the Mech's rocket launcher: at the target's feet, led (CHANGE 13)
		if (MechAimsRocket(pBotEnemy))
		{
			vEnemyOrigin = MechRocketAim(pBotEnemy, vEnemyOrigin);
			bMechRocket = true;
		}
		break;
	default:
		break;
	}

	// time to update aim offset
	if (m_fGetAimVectorTime < gpGlobals->time)
	{
		float fSpeed;

		// Store the enemy details, instead of working them out each time
		// Get bot's reputation with this guy...

		if (m_pEnemyRep == nullptr) // Isn't a player (monster or breakable...)
		{
			// Aim factor dependant on skill
			m_fAimFactor = static_cast<float>(MAX_BOT_SKILL) - static_cast<float>(m_Profile.m_iSkill);
			// get a 0 to 1 representation factor.
			m_fAimFactor /= MAX_BOT_SKILL;

			fSpeed = 0.5f;
		}
		else
		{
			const int iRep = m_pEnemyRep->CurrentRep();
			// Aim factor dependant on skill and reputation.
			m_fAimFactor = static_cast<float>(MAX_BOT_SKILL) - static_cast<float>(m_Profile.m_iSkill) + static_cast<float>(BOT_MAX_REP - iRep);
			// get a 0 to 1 representation factor.
			m_fAimFactor /= MAX_BOT_SKILL + BOT_MAX_REP;

			fSpeed = static_cast<float>(iRep) / BOT_MAX_REP;

			if (fSpeed == 0.0f)
				fSpeed = 0.1f;
		}

		// how far it may miss by goes with the size of what it aims at: a man's, not the whole vehicle's (CHANGE 61)
		const Vector vEnemyFactors = (bExposed ? Vector(32.0f, 32.0f, 72.0f) : pBotEnemy->v.size) / 2 + pBotEnemy->v.velocity;

		// snipers better aim,
		//if (gBotGlobals.IsMod(MOD_TFC) && pev->playerclass == TFC_CLASS_SNIPER)
		//	vEnemyFactors = vEnemyFactors / 3;

		m_fAimFactor *= 1 - m_Profile.m_fAimSkill;

		const float fleX = m_fAimFactor * vEnemyFactors.x;
		const float fleY = m_fAimFactor * vEnemyFactors.y;
		const float fleZ = m_fAimFactor * vEnemyFactors.z;

		const float flX = RANDOM_FLOAT(-fleX, fleX);
		const float flY = RANDOM_FLOAT(-fleY, fleY);
		const float flZ = RANDOM_FLOAT(-fleZ, fleZ);

		// near the edge of the haze it aims wilder, up to twice (CHANGE 35)
		m_vOffsetVector = Vector(flX, flY, flZ) * haze::blur(HazeSight(), DistanceFromEdict(pBotEnemy));

		if (m_bZoom)
			m_vOffsetVector = m_vOffsetVector * 0.5f;

		// Wait another while before picking up a new offset vector
		m_fGetAimVectorTime = gpGlobals->time + RANDOM_FLOAT(m_Profile.m_fAimTime - 0.2f, m_Profile.m_fAimTime + 0.2f) * fSpeed;
	}

	// a rocket's blast covers most of the error the offset stands for, and the lead already counts the target's walk
	return vEnemyOrigin + m_vOffsetVector * (bMechRocket ? MECH_AIM_OFFSET : 1.0f);
}

float CBot::DistanceFrom(const Vector& vOrigin, const bool twoD) const
{
	// get distance from origin

	if (twoD) // 2 d distance (x and y) only?
		return (vOrigin - GetGunPosition()).Length2D();

	return (vOrigin - GetGunPosition()).Length();
}

edict_t* CBot::BotCheckForWeldables()
{
	constexpr float MAX_WELDABLE_DISTANCE = 80.0f;
	edict_t* pWeldable = nullptr;

	// Iterate through all entities of type "func_weldable"
	while ((pWeldable = UTIL_FindEntityByClassname(pWeldable, "func_weldable")) != nullptr)
	{
		// Check if the weldable is damaged and visible
		if (pWeldable->v.health <= 0 || pWeldable->v.health >= pWeldable->v.max_health)
		{
			continue; // Skip invalid weldables
		}

		if (!FVisible(pWeldable))
		{
			continue; // Skip if not visible
		}

		// Check if the weldable is within the desired distance
		const float distance = DistanceFromEdict(pWeldable);

		if (distance < MAX_WELDABLE_DISTANCE)
		{
			return pWeldable; // Return the first valid weldable
		}
	}

	return nullptr; // No valid weldable found
}

float CBot::DistanceFromEdict(const edict_t* pEntity) const
{
	// edict distance this time
	return DistanceFrom(EntityOrigin(pEntity));
}

// Whether the haze, or on a Strategy map a vehicle's smoke, hides this from a player where the bot stands, so from the bot too (CHANGE 35).
bool CBot::InHaze(const edict_t* pEntity) const
{
	if (pEntity == nullptr)
		return false;

	if (haze::hides(HazeSight(), DistanceFromEdict(pEntity)))
		return true;

	return StratOn() && SmokeBetween(GetGunPosition(), EntityOrigin(pEntity));
}

namespace
{
	// WHAT A STANDING BOT SAW A MOMENT AGO (CHANGE 52, bot_sight.h)
	sight::Place g_SightEye[MAX_PLAYERS + 1];
	std::vector<sight::Seen> g_SightSeen[MAX_PLAYERS + 1]; // by the bot's edict index, then the thing's; made when first used
	std::vector<sight::Place> g_SightThing;
	float g_fSightClock = 0.0f;

	// The bot's eye to a point: nothing between, or the thing itself is what is met first. With bShort the world is asked alone before: where it stands
	// in the way before the thing's own box begins, no other obstacle can change the answer, and the dear trace against everybody is spared.
	// Then everybody is asked as a plain box (CHANGE 54): for a line through a man's box the engine works out all his bones, and that only matters
	// where somebody else's box is what is met first.
	bool SightRay(const Vector& vEye, const Vector& vTo, const edict_t* pEntity, edict_t* pSelf, const bool bShort)
	{
		TraceResult tr;

		if (bShort)
		{
			(*g_engfuncs.pfnTraceModel)(vEye, vTo, 0, INDEXENT(0), &tr);

			if (tr.flFraction < 1.0f && !tr.fStartSolid && !tr.fAllSolid &&
				!sight::reaches(&vEye.x, &tr.vecEndPos.x, &pEntity->v.absmin.x, &pEntity->v.absmax.x))
				return false;

			gpGlobals->trace_flags |= sight::SIMPLE_BOX; // for the next trace alone: the engine clears it
			UTIL_TraceLine(vEye, vTo, dont_ignore_monsters, pSelf, &tr);

			const edict_t* pMet = tr.pHit;

			switch (sight::byBoxes(tr.flFraction, pMet == pEntity, pMet != nullptr && pMet->v.solid == SOLID_BSP, tr.fStartSolid || tr.fAllSolid))
			{
			case sight::SEEN: return true;
			case sight::HIDDEN: return false;
			default: break; // somebody's box is before it: whether he himself is, only his bones tell
			}
		}

		UTIL_TraceLine(vEye, vTo, dont_ignore_monsters, pSelf, &tr);

		return tr.flFraction >= 1.0f || tr.pHit == pEntity;
	}
}

// FVisible for the round of looks at everything about. On a Strategy map a bot that stands keeps for 3 to 5 seconds what it saw of a thing, or of a man
// of its own side, that stands too. Not of its enemy, nor of anybody who may be one: those are looked at every time. rcbot_st_sight 0: never.
bool CBot::FVisibleAgain(const edict_t* pEntity, const int iIndex)
{
	const int iBot = ENTINDEX(m_pEdict);

	if (!StratOn() || !g_Strat.bSight || pEntity == m_pEnemy || iIndex <= 0 || iIndex >= gpGlobals->maxEntities || iBot <= 0 || iBot > MAX_PLAYERS)
		return FVisible(pEntity);

	const bool bMan = (pEntity->v.flags & (FL_CLIENT | FL_FAKECLIENT | FL_MONSTER)) != 0;

	if (bMan && (pev->team <= 0 || pEntity->v.team != pev->team))
		return FVisible(pEntity);

	// another map: its clock starts again, and nothing is where it was
	if (gpGlobals->time < g_fSightClock || g_SightThing.size() != static_cast<std::size_t>(gpGlobals->maxEntities))
	{
		g_SightThing.assign(gpGlobals->maxEntities, sight::Place());

		for (std::vector<sight::Seen>& seen : g_SightSeen)
			seen.clear();
	}

	g_fSightClock = gpGlobals->time;

	std::vector<sight::Seen>& vSeen = g_SightSeen[iBot];

	if (vSeen.empty())
		vSeen.assign(gpGlobals->maxEntities, sight::Seen());

	if (InHaze(pEntity))
		return false;

	const Vector vEye = GetGunPosition(), vThing = EntityOrigin(pEntity);
	const std::uint16_t uEye = g_SightEye[iBot].is(&vEye.x, m_pEdict->serialnumber);
	const std::uint16_t uThing = g_SightThing[iIndex].is(&vThing.x, pEntity->serialnumber);
	const unsigned uNow = static_cast<unsigned>(gpGlobals->time * 20.0f);
	sight::Seen& seen = vSeen[iIndex];

	if (!seen.knows(uEye, uThing, uNow, static_cast<unsigned>(iIndex + iBot)))
		seen.keep(uEye, uThing, uNow, FVisible(pEntity));

	return seen.yes;
}

bool CBot::FVisible(const edict_t* pEntity)
{
	// is this edict visible?

	if (InHaze(pEntity))
	{
		if (pEntity == m_pEnemy)
		{
			RemoveCondition(BOT_CONDITION_SEE_ENEMY_BODY);
			RemoveCondition(BOT_CONDITION_SEE_ENEMY_HEAD);
			RemoveCondition(BOT_CONDITION_SEE_ENEMY);
		}

		return false;
	}

	if (pEntity == m_pEnemy)
	{
		UpdateCondition(BOT_CONDITION_SEE_ENEMY_BODY);
		RemoveCondition(BOT_CONDITION_SEE_ENEMY_HEAD);
	}

	const Vector vOrigin = EntityOrigin(pEntity);
	const bool bShort = StratOn() && g_Strat.bSight; // the same answer for less (CHANGE 52)

	if (SightRay(GetGunPosition(), vOrigin, pEntity, pev->pContainingEntity, bShort))
		return true;

	// something is before the edict

	// this is my enemy, and i probably cant see his body area
	if (pEntity == m_pEnemy)
	{
		// condition...
		RemoveCondition(BOT_CONDITION_SEE_ENEMY_BODY);
	}

	// find out if we can see its head then
	if (SightRay(GetGunPosition(), pEntity->v.origin + pEntity->v.view_ofs, pEntity, pev->pContainingEntity, bShort))
	{
		if (m_pEnemy == pEntity)
		{
			UpdateCondition(BOT_CONDITION_SEE_ENEMY_HEAD);
		}

		return true;
	}

	if (pEntity == m_pEnemy)
	{
		// see everything!
		RemoveCondition(BOT_CONDITION_SEE_ENEMY_BODY);
		RemoveCondition(BOT_CONDITION_SEE_ENEMY_HEAD);
		RemoveCondition(BOT_CONDITION_SEE_ENEMY);
	}

	return false;
}

bool CBot::FVisible(const Vector& vecOrigin) const
{
	// see if vector is visible, simple traceline ..
	TraceResult tr;

	UTIL_TraceLine(GetGunPosition(), vecOrigin, ignore_monsters, pev->pContainingEntity, &tr);

	return tr.flFraction >= 1.0f;
}

bool CBot::FInViewCone(Vector* pOrigin) const
{
	//if (gBotGlobals.IsMod(MOD_SVENCOOP))
	//{
	//	// Use 2d LOS for svencoop for seeing ospreys etc easier
	//	return BotFunc_FInViewCone(pOrigin, m_pEdict);
	//}

	return DotProductFromOrigin(pOrigin) > 0.5f; // 60 degree field of view
}

float CBot::DotProductFromOrigin(const Vector* pOrigin) const
{
	static Vector vecLOS;
	static float flDot;

	// in fov? Check angle to edict
	UTIL_MakeVectors(pev->v_angle);

	vecLOS = *pOrigin - GetGunPosition();
	vecLOS = vecLOS.Normalize();

	flDot = DotProduct(vecLOS, gpGlobals->v_forward);

	return flDot;
}

// Update conditions that can be updated regularly
// cannot update enemy damage or heavy damage conditions etc.
void CBot::UpdateConditions()
{
	//int iWpn;

	//////////////////
	// Squad conditions - do every time a bot thinks...
	if (m_pSquadLeader)
	{
		TraceResult tr;

		UTIL_TraceLine(GetGunPosition(), EntityOrigin(m_pSquadLeader), ignore_monsters, ignore_glass, m_pEdict, &tr);

		if (tr.flFraction >= 1.0f)
			UpdateCondition(BOT_CONDITION_SEE_SQUAD_LEADER);
		else
			RemoveCondition(BOT_CONDITION_SEE_SQUAD_LEADER);
	}

	if (m_fLastUpdateConditions > gpGlobals->time)
		return;

	RemoveCondition(BOT_CONDITION_HAS_WEAPON);
	RemoveCondition(BOT_CONDITION_ENEMY_OCCLUDED);
	RemoveCondition(BOT_CONDITION_TASK_EDICT_NA);
	RemoveCondition(BOT_CONDITION_HAS_WEAPON);

	if (m_Weapons.GetBestWeaponId(this, nullptr) > 0)
	{
		//m_pBestWeaponId = m_Weapons.GetWeapon(iWpn);

		// bot has a weapon!
		UpdateCondition(BOT_CONDITION_HAS_WEAPON);
	}
	//m_pBestWeaponId = NULL;

	if (gBotGlobals.IsNS() && IsMarine())
	{
		m_iPrimaryWeaponId = m_Weapons.GetPrimaryWeaponId();
		m_iSecondaryWeaponId = m_Weapons.GetSecondaryWeaponId();
	}

	// Do i have an enemy
	if (m_pEnemy)
	{
		// can i see it?
		if (!HasCondition(BOT_CONDITION_SEE_ENEMY))
		{
			UpdateCondition(BOT_CONDITION_ENEMY_OCCLUDED);
		}
		else
		{
			// yep? is it dead?
			if (!EntityIsAlive(m_pEnemy))
			{
				// Enemy dead...
				// update time...

				UpdateCondition(BOT_CONDITION_ENEMY_DEAD);
			}
		}
	}

	// Have i got a task//?
	if ((m_CurrentTask = m_Tasks.CurrentTask()) != nullptr)
	{
		// check if task edict is valid
		edict_t* pTaskEdict;

		if ((pTaskEdict = m_CurrentTask->TaskEdict()) != nullptr)
		{
			if (FNullEnt(pTaskEdict))
			{
				// task edict not available anymore
				// i.e. edict died/exploded/whatever a while back
				// and doesnt exist anymore
				UpdateCondition(BOT_CONDITION_TASK_EDICT_NA);
				m_CurrentTask->SetEdict(nullptr);
			}
		}
	}

	// don't update conditions for another while
	m_fLastUpdateConditions = gpGlobals->time + m_fReactionTime;
}

// changes the bot's weapon
bool CBot::SwitchWeapon(const byte iId)
{
	// already using this weapon?
	// nothing to do
	if (IsCurrentWeapon(iId))
		return true; // "successful"

	if (gBotGlobals.IsMod(MOD_TS) || m_Weapons.HasWeapon(m_pEdict, iId))
	{
		if (gBotGlobals.IsMod(MOD_TS))
		{
			usercmd_t user;

			user.lerp_msec = 0;
			user.msec = 0;
			user.viewangles = pev->v_angle;
			user.forwardmove = 0;
			user.sidemove = 0;
			user.upmove = 0;
			user.lightlevel = 127;
			user.buttons = 0;
			user.impulse = 0;
			user.weaponselect = iId;
			user.impact_index = 0;
			user.impact_position = Vector(0, 0, 0);
			// send a client update command
#ifndef RCBOT_META_BUILD
			CmdStart(m_pEdict, &user, 0);
			CmdEnd(m_pEdict);
#else
			MDLL_CmdStart(m_pEdict, &user, 0);
			MDLL_CmdEnd(m_pEdict);
#endif
			if (gBotGlobals.IsMod(MOD_TS))
			{
				// hack
				m_pCurrentWeapon = m_Weapons.GetWeapon(iId);
				if (m_pCurrentWeapon->GetID() == 0)
					m_pCurrentWeapon->SetWeapon(iId, nullptr);
			}
		}
		// DMC weapon switching
		// MUCH weirder than normal mods.
		else if (gBotGlobals.IsMod(MOD_DMC))
			// Different method of choosing weapon in DMC.
		{
			usercmd_t user;

			user.lerp_msec = 0;
			user.msec = 0;
			user.viewangles = pev->v_angle;
			user.forwardmove = 0;
			user.sidemove = 0;
			user.upmove = 0;
			user.lightlevel = 127;
			user.buttons = 0;
			user.impulse = 0;
			user.weaponselect = iId;
			user.impact_index = 0;
			user.impact_position = Vector(0, 0, 0);
			// send a client update command
#ifndef RCBOT_META_BUILD
			CmdStart(m_pEdict, &user, 0);
			CmdEnd(m_pEdict);
#else
			MDLL_CmdStart(m_pEdict, &user, 0);
			MDLL_CmdEnd(m_pEdict);
#endif
			// hack
			m_pCurrentWeapon = m_Weapons.GetWeapon(iId);
		}
		else
		{
			CBotWeapon* pWeapon;

			// simply see if the weapon exists...
			if ((pWeapon = m_Weapons.GetWeapon(iId)) != nullptr)
			{
				// get its class name from our list
				char* szClassname = pWeapon->GetClassname();

				// crap.. something wrong
				if (szClassname == nullptr)
					BugMessage(nullptr, "CBot::SwitchWeapon() : szClassname NULL (CBotWeapon::GetClassname() returned NULL)");
				else // yay, select our weapon!
					FakeClientCommand(m_pEdict, "%s\n", szClassname);
			}
		}
	}
	else
		return false;

	m_bZoom = false;

	return true;
}

void CBot::WorkViewAngles()
{
	m_CurrentTask = m_Tasks.CurrentTask();

	// hit, and nobody to be seen: a look at where it came from, unless it aims at something of its own (CHANGE 56)
	if (m_Fight.turnTo > gpGlobals->time && m_pEnemy == nullptr && (m_CurrentLookTask == BOT_LOOK_TASK_NEXT_WAYPOINT ||
		m_CurrentLookTask == BOT_LOOK_TASK_LOOK_AROUND || m_CurrentLookTask == BOT_LOOK_TASK_NONE))
	{
		SetViewAngles(Vector(m_Fight.from[0], m_Fight.from[1], m_Fight.from[2]));
		return;
	}

	// We have a task for looking
	// what do we want to look at?
	switch (m_CurrentLookTask)
	{
		// nothing...
	case BOT_LOOK_TASK_NONE:
		break;
	case BOT_LOOK_TASK_FACE_ENTITY: //TODO: Experimental [APG]RoboCop[CL]
	{
		// face entity
		// get the edict
		edict_t* pEdict = m_CurrentTask->TaskEdict();

		// check if the edict is valid and not a null entity
		if (pEdict && !FNullEnt(pEdict))
		{
			// if it is, face it
			SetViewAngles(pEdict->v.origin);
		}
		else
		{
			// if not, clear the task
			m_CurrentLookTask = BOT_LOOK_TASK_NONE;
		}
	}
	break;
	case BOT_LOOK_TASK_FACE_NEAREST_REMEMBER_POS:

		if (m_bNearestRememberPointVisible && !m_pEnemy && m_bLookingForEnemy)
		{
			SetViewAngles(m_vNearestRememberPoint.GetVector());
		}
		else
			m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;

		break;
	case BOT_LOOK_TASK_FACE_GROUND:
		SetViewAngles(pev->origin - Vector(0, 0, 4096.0f));
		break;
		// our next waypoint?
	case BOT_LOOK_TASK_NEXT_WAYPOINT:
	{
		/*	bool bLookAtCurrent = true;
			int iNextwpt;

			if ( (m_iCurrentWaypointIndex != -1) &&
				 ((iNextwpt=GetNextWaypoint()) != -1) )
			{
				if ( (WaypointFlags(m_iCurrentWaypointIndex) == 0) &&
					 (WaypointFlags(iNextwpt) == 0))
				{
					bLookAtCurrent = false;

					SetViewAngles(WaypointOrigin(iNextwpt));
				}
			}

			if ( bLookAtCurrent )*/
		SetViewAngles(m_vMoveToVector);
	}
	break;
	// look around for fun..
	case BOT_LOOK_TASK_LOOK_AROUND:
	{
		// slow looking speed
		//m_fTurnSpeed = 0.8f;

		if (m_fLastLookTime < gpGlobals->time)
		{
			m_fLastLookTime = gpGlobals->time + RANDOM_FLOAT(2.0f, 5.0f);

			float fIdealYaw = pev->ideal_yaw + (RANDOM_FLOAT(0.0f, 180.0f) - 90.0f);

			UTIL_FixFloatAngle(&fIdealYaw);

			UTIL_MakeVectors(Vector(0, fIdealYaw, 0));

			m_vCurrentLookDir = GetGunPosition() + gpGlobals->v_forward * 64;
		}

		SetViewAngles(m_vCurrentLookDir);
	}
	break;
	// look about the same area we saw an enemy
	case BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY:

		if (m_fSearchEnemyTime < gpGlobals->time)
		{
			m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
			break;
		}

		if (m_pLastEnemy == nullptr)
		{
			m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_ENEMY;
		}
		else
		{
			SetViewAngles(m_vLastSeeEnemyPosition.GetVector());
		}
		break;
		// look around-ish
	case BOT_LOOK_TASK_SEARCH_FOR_ENEMY:

		if (m_fSearchEnemyTime < gpGlobals->time)
		{
			m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
			break;
		}

		//		m_fTurnSpeed = 0.4; // Slow searching speed

		if (m_fLastLookTime < gpGlobals->time)
		{
			// Don't want to jitter all the time!
			// only set the view direction every few seconds
			// mainly dependant on bots skill.

			Vector vBaseLookOrigin;

			if (m_pLastEnemy != nullptr && EntityIsAlive(m_pLastEnemy))
			{
				//m_fTurnSpeed = 20.0f;

				vBaseLookOrigin = m_vLastSeeEnemyPosition.GetVector();
			}
			else if (m_bMoveToIsValid)
			{
				vBaseLookOrigin = m_vMoveToVector;
			}
			else
			{
				m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;
				break;
			}

			Vector vRandom = Vector(RANDOM_FLOAT(0.0f, 128.0f) - 64.0f, RANDOM_FLOAT(0.0f, 128.0f) - 64.0f,
				RANDOM_FLOAT(0.0f, 128.0f) - 64.0f);
			vRandom = vRandom.Normalize();
			vRandom = vRandom * 64;

			m_vCurrentLookDir = vBaseLookOrigin + vRandom;
			m_fLastLookTime = gpGlobals->time + RANDOM_FLOAT(2.0f, 4.0f);
		}

		SetViewAngles(m_vCurrentLookDir);

		break;
		// gotta face the enemy to shoot the thing
	case BOT_LOOK_TASK_FACE_ENEMY:
		// erratic look behaviour so we sometimes miss
	{
		const float fTempspeed = m_fTurnSpeed;

		//m_fTurnSpeed = 10.0f *m_Profile.m_fAimSpeed;
		m_fTurnSpeed = 15 * (1 - m_Profile.m_fAimSpeed);
		if (m_fTurnSpeed <= 0.0f)
			m_fTurnSpeed = 1.0f;

		if (m_pEnemy)
		{
			// Get the aim vector of the enemy dependant
			// on the bots skill, enemy's size and speed.
			if (StratAims())
			{
				// as fast in a long frame as in many short ones, and as far ahead of a moving man as the view is behind him (CHANGE 62)
				const float fTurns = m_fTurnSpeed, fFrame = gpGlobals->time - m_fStratAimed;

				m_fStratAimed = gpGlobals->time;
				m_vStratAim = GetAimVector(m_pEnemy);
				m_bStratHead = false;

				if ((m_pEnemy->v.flags & (FL_CLIENT | FL_MONSTER)) != 0 && !MechAimsRocket(m_pEnemy))
					m_vStratAim = StratAimAt(m_pEnemy, fight::lead(fTurns));   // (CHANGE 63)

				m_fTurnSpeed = fight::turnDivisor(fTurns, fFrame > 0.0f && fFrame < 1.0f ? fFrame : fight::FRAME_WAS);
				SetViewAngles(m_vStratAim);
			}
			else
				SetViewAngles(GetAimVector(m_pEnemy));
		}
		else
		{
			// Had an enemy but lost it or killed it
			// search for another/same enemy again
			m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY;
			m_fSearchEnemyTime = gpGlobals->time + RANDOM_FLOAT(5.0f, 8.0f);
		}

		m_fTurnSpeed = fTempspeed;
	}
	break;

	case BOT_LOOK_TASK_FACE_TEAMMATE:
		//SetViewAngles(m_CurrentLookTask.vLookVec);
		break;
	case BOT_LOOK_TASK_FACE_TASK_VECTOR:
		if (m_CurrentTask)
			SetViewAngles(m_CurrentTask->TaskVector());
		else
			m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
		break;
		//try to face sound
	case BOT_LOOK_TASK_FACE_GOAL_OBJECT:
		//		if ( m_GoalTask.Task() != BOT_TASK_NONE )
		//		{
		//			SetViewAngles(m_GoalTask.TaskVector());
		//		}
		m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
		break;
		// got a task with an edict stored that we need
		// to face? (e.g. a button to press it)
	case BOT_LOOK_TASK_FACE_TASK_EDICT:

		m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

		if (m_CurrentTask)
		{
			edict_t* pTaskEdict;

			if ((pTaskEdict = m_CurrentTask->TaskEdict()) != nullptr)
			{
				Vector vOrigin = AbsOrigin(pTaskEdict); // EntityOrigin

				// could have problems for somethings
				if (IsMarine())
				{
					switch (m_CurrentTask->Task())
					{
						// if I want to build, don't face exact origin
					case BOT_TASK_BUILD:
					case BOT_TASK_USE_AMMO_DISP:
						// face origin of buildable but same height as my self
						vOrigin = pTaskEdict->v.origin;
						vOrigin.z = pev->origin.z;
						break;
					default:
						break;
					}
				}

				SetViewAngles(vOrigin);
				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;
			}
		}
		break;
	}
}

// ChangeAngles - adapted by Whistler (http://forums.bots-united.com/member.php?u=786)

void BotFunc_ChangeAngles(float* fSpeed, const float* fIdeal, float* fCurrent, float* fUpdate)
{
	float fCurrent180;  // current +/- 180 degrees

	// turn from the current v_angle yaw to the ideal_yaw by selecting
	// the quickest way to turn to face that direction

	// find the difference in the current and ideal angle
	const float fDiff = std::fabs(*fCurrent - *fIdeal);

	// check if the bot is already facing the ideal_yaw direction...
	if (fDiff <= 0.1f)
	{
		*fSpeed = fDiff;

		return;
	}

	// check if difference is less than the max degrees per turn
	*fSpeed = std::min(fDiff, *fSpeed); // just need to turn a little bit (less than max)

	// here we have four cases, both angle positive, one positive and
	// the other negative, one negative and the other positive, or
	// both negative.  handle each case separately...

	if (*fCurrent >= 0 && *fIdeal >= 0)  // both positive
	{
		if (*fCurrent > *fIdeal)
			*fCurrent -= *fSpeed;
		else
			*fCurrent += *fSpeed;
	}
	else if (*fCurrent >= 0 && *fIdeal < 0)
	{
		fCurrent180 = *fCurrent - 180;

		if (fCurrent180 > *fIdeal)
			*fCurrent += *fSpeed;
		else
			*fCurrent -= *fSpeed;
	}
	else if (*fCurrent < 0 && *fIdeal >= 0)
	{
		fCurrent180 = *fCurrent + 180;
		if (fCurrent180 > *fIdeal)
			*fCurrent += *fSpeed;
		else
			*fCurrent -= *fSpeed;
	}
	else  // (current < 0) && (ideal < 0)  both negative
	{
		if (*fCurrent > *fIdeal)
			*fCurrent -= *fSpeed;
		else
			*fCurrent += *fSpeed;
	}

	UTIL_FixFloatAngle(fCurrent);

	*fUpdate = *fCurrent;
}

void CBot::ChangeAngles(float* fSpeed, const float* fIdeal, float* fCurrent, float* fUpdate)
{
	BotFunc_ChangeAngles(fSpeed, fIdeal, fCurrent, fUpdate);
	/*
   float fCurrent180;  // current +/- 180 degrees
   float fDiff;

   // turn from the current v_angle yaw to the ideal_yaw by selecting
   // the quickest way to turn to face that direction

   // find the difference in the current and ideal angle
   fDiff = fabs(*fCurrent - *fIdeal);

   // check if the bot is already facing the ideal_yaw direction...
   if (fDiff <= 0.1)
   {
	*fSpeed = fDiff;

	  return;
   }

   // check if difference is less than the max degrees per turn
   if (fDiff < *fSpeed)
	  *fSpeed = fDiff;  // just need to turn a little bit (less than max)

   // here we have four cases, both angle positive, one positive and
   // the other negative, one negative and the other positive, or
   // both negative.  handle each case separately...

   if ((*fCurrent >= 0) && (*fIdeal >= 0))  // both positive
   {
	  if (*fCurrent > *fIdeal)
		 *fCurrent -= *fSpeed;
	  else
		 *fCurrent += *fSpeed;
   }
   else if ((*fCurrent >= 0) && (*fIdeal < 0))
   {
	  fCurrent180 = *fCurrent - 180;

	  if (fCurrent180 > *fIdeal)
		 *fCurrent += *fSpeed;
	  else
		 *fCurrent -= *fSpeed;
   }
   else if ((*fCurrent < 0) && (*fIdeal >= 0))
   {
	  fCurrent180 = *fCurrent + 180;
	  if (fCurrent180 > *fIdeal)
		 *fCurrent += *fSpeed;
	  else
		 *fCurrent -= *fSpeed;
   }
   else  // (current < 0) && (ideal < 0)  both negative
   {
	  if (*fCurrent > *fIdeal)
		 *fCurrent -= *fSpeed;
	  else
		 *fCurrent += *fSpeed;
   }

   UTIL_FixFloatAngle(fCurrent);

   *fUpdate = *fCurrent;*/
}
/*

void CBot :: ChangeAngles ( float *fSpeed, float *fIdeal, float *fCurrent, float *fUpdate )
{
   float fCurrent180;  // current +/- 180 degrees
   float fDiff;

   // turn from the current v_angle yaw to the ideal_yaw by selecting
   // the quickest way to turn to face that direction

   // find the difference in the current and ideal angle
   fDiff = fabs(*fCurrent - *fIdeal);

   // check if the bot is already facing the ideal_yaw direction...
   if (fDiff <= 0.1)
   {
	   *fSpeed = fDiff;

	  return;  // return number of degrees turned
   }

   // check if difference is less than the max degrees per turn
   if (fDiff < *fSpeed)
	  *fSpeed = fDiff;  // just need to turn a little bit (less than max)

   // here we have four cases, both angle positive, one positive and
   // the other negative, one negative and the other positive, or
   // both negative.  handle each case separately...

   if ((*fCurrent >= 0) && (*fIdeal >= 0))  // both positive
   {
	  if (*fCurrent > *fIdeal)
		 *fCurrent -= *fSpeed;
	  else
		 *fCurrent += *fSpeed;
   }
   else if ((*fCurrent >= 0) && (*fIdeal < 0))
   {
	  fCurrent180 = *fCurrent - 180;

	  if (fCurrent180 > *fIdeal)
		 *fCurrent += *fSpeed;
	  else
		 *fCurrent -= *fSpeed;
   }
   else if ((*fCurrent < 0) && (*fIdeal >= 0))
   {
	  fCurrent180 = *fCurrent + 180;
	  if (fCurrent180 > *fIdeal)
		 *fCurrent += *fSpeed;
	  else
		 *fCurrent -= *fSpeed;
   }
   else  // (current < 0) && (ideal < 0)  both negative
   {
	  if (*fCurrent > *fIdeal)
		 *fCurrent -= *fSpeed;
	  else
		 *fCurrent += *fSpeed;
   }

   UTIL_FixFloatAngle(fCurrent);

   *fUpdate = *fCurrent;
}*/

void CBot::SetViewAngles(const Vector& pOrigin)
// make the bot face pOrigin.
{
	/*
	vector<ga_value> inputs;
	vector<ga_value> outputs;

	UTIL_MakeVectors(pev->v_angle);

	Vector v_comp = ((pOrigin-GetGunPosition()).Normalize() - gpGlobals->v_forward).Normalize();

	inputs.emplace_back(v_comp.x);
	inputs.emplace_back(v_comp.y);
	inputs.emplace_back(v_comp.z);

	vector <ga_value> weights;

	bool bGiveUpdate = false;

	bool bExecute = true;

	if ( bSetPrevAimOrigin == false )
	{
		bSetPrevAimOrigin = true;
		vPrevAimOrigin = pOrigin;
	}

	if ( m_fAimLearnTime < gpGlobals->time )
	{
		float fFitness = 8192.0f / ( (GetGunPosition()+(gpGlobals->v_forward*DistanceFrom(vPrevAimOrigin)))-pOrigin).Length();

		bAimStopMoving = (fFitness<750.0f);

		bGiveUpdate = true;

		m_pAimingGAVals->setFitness(fFitness);

		BotMessage(NULL,0,"Fitness : %0.2f",fFitness);

		m_pAimingGA->addToPopulation(m_pAimingGAVals->copy());

		if ( m_pAimingGA->canPick() )
		{
			IIndividual *ind = m_pAimingGA->pick();

			m_pAimingGAVals->freeMemory();
			delete m_pAimingGAVals;

			m_pAimingGAVals = (CBotGAValues*)ind;
			m_pAimingGAVals->setFitness(0);

			m_pAiming->trainOutputs(m_pAimingGAVals->returnVector());
		}
		else
		{
			vector<ga_value> weights;
			m_pAiming->randomize();

			m_pAimingGAVals->setVector(weights);
			m_pAimingGAVals->setFitness(0);
			m_pAiming->execute(&outputs,&inputs);

			m_pAiming->getOutputs(m_pAimingGAVals->returnVector());

			bExecute = false; // done already
		}

		//m_pAimingGAVals->getVector(&weights);

		//m_pAiming->setWeights(weights);

		vPrevAimOrigin = pOrigin;

		m_fAimLearnTime = gpGlobals->time + 0.333f;
	}

	if ( bExecute )
		m_pAiming->execute(&outputs,&inputs);

	pev->v_angle.x = (outputs[0]*360)-180.0f;
	pev->v_angle.y = (outputs[1]*360)-180.0f;

	if ( pev->v_angle.x < -90.0f )
		pev->v_angle.x = -90.0f;
	if ( pev->v_angle.x > 90.0f )
		pev->v_angle.x = 90.0f;

	if ( bGiveUpdate )
	{
		BotMessage(NULL,0,"x: %0.2f, y: %0.2f",pev->v_angle.x,pev->v_angle.y);
	}

	pev->angles.x = -pev->v_angle.x/3;
	pev->angles.y = pev->v_angle.y;

	UTIL_FixAngles(&pev->v_angle);
	UTIL_FixAngles(&pev->angles);//*/

	///*

	Vector vComponent;
	Vector vAngles;

	float fTurnSpeed;

	bool bUsePitch = false;
	const eClimbType iClimbType = GetClimbType();
	const bool bCanClimb = iClimbType != BOT_CLIMB_NONE;

	// if possible, stay looking one direction when climbing ladder ("ladder angles")
	// best results is 0
	if (constexpr double epsilon = 0.00001; std::abs(gBotGlobals.m_fUpdateLadderTime - (-1)) > epsilon && m_fUpdateLadderAngleTime < gpGlobals->time)
	{
		UnSetLadderAngleAndMovement();
		m_fUpdateLadderAngleTime = gpGlobals->time + gBotGlobals.m_fUpdateLadderTime;
	}

	if (IsSkulk() && (iClimbType == BOT_CLIMB_WALL_STICKING || // current wall-sticking
		iClimbType == BOT_CLIMB_TRYING_WALL_STICK) &&
		m_CurrentLookTask != BOT_LOOK_TASK_FACE_ENEMY) // trying to wall-stick
	{
		// stay facing the wall

		// let "move up" and "move down" do the work
		//vAngles.x = 0;

		vComponent = m_vMoveToVector - GetGunPosition();
		vAngles = UTIL_VecToAngles(vComponent);
		UTIL_FixAngles(&vAngles);
	}
	else if (bCanClimb && LadderAnglesSet())
	{
		vAngles = GetLadderAngles();

		bUsePitch = true;
		//	m_fTurnSpeed = 12.0f;
	}
	else
	{
		vComponent = pOrigin - GetGunPosition();

		vAngles = UTIL_VecToAngles(vComponent);

		UTIL_FixAngles(&vAngles);

		// ladder angles
		if (bCanClimb && m_CurrentLookTask == BOT_LOOK_TASK_NEXT_WAYPOINT)
		{
			constexpr float LADDER_ANGLE_UP = 40.0f;   // Angle of elevation
			constexpr float LADDER_ANGLE_DOWN = -40.0f; // Angle of depression

			const int iLadderDir = GetLadderDir(); // Ladder Direction

			// Set ladder angles based on direction
			if (iLadderDir == 1)
				vAngles.x = LADDER_ANGLE_UP;
			else if (iLadderDir == -1)
				vAngles.x = LADDER_ANGLE_DOWN;
			SetLadderAngles(vAngles);

			bUsePitch = true;

			// Ensure MAX_JUMP_HEIGHT is appropriate for turn speed
			m_fTurnSpeed = MAX_JUMP_HEIGHT;
		}
		else if (LadderAnglesSet())
			UnSetLadderAngleAndMovement();
	}

	m_CurrentTask = m_Tasks.CurrentTask();

	// get the current task name
	//if (m_CurrentTask != nullptr)
	//	eBotTask iCurrentTask = m_CurrentTask->Task();

	vAngles.z = 0;
	pev->v_angle.z = 0;

	float zComp = m_vMoveToVector.z - pev->origin.z;

	if (zComp < 0)
		zComp = -zComp;

	if (bUsePitch == false)
	{
		if (m_CurrentLookTask)
		{
			switch (m_CurrentLookTask)
			{
			case BOT_LOOK_TASK_SEARCH_FOR_ENEMY:
			case BOT_LOOK_TASK_FACE_ENEMY:
			case BOT_LOOK_TASK_FACE_TEAMMATE:
			case BOT_LOOK_TASK_FACE_GOAL_OBJECT:
			case BOT_LOOK_TASK_FACE_ENTITY:
			case BOT_LOOK_TASK_FACE_TASK_VECTOR:
			case BOT_LOOK_TASK_FACE_TASK_EDICT:
			case BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY:
			case BOT_LOOK_TASK_FACE_GROUND:
			case BOT_LOOK_TASK_LOOK_AROUND:
				bUsePitch = true;
				break;
			default:
				bUsePitch = false;
				break;
			}
		}
	}

	if (bUsePitch == false)
	{
		// Bot is swimming need to look up/down.
		if (pev->waterlevel > 0)
		{
			bUsePitch = true;
		}
		else if (zComp > MAX_JUMP_HEIGHT)
			bUsePitch = true;
	}

	if (bUsePitch)
	{
		pev->idealpitch = -vAngles.x;
	}
	else
		pev->idealpitch = 0;

	pev->ideal_yaw = vAngles.y;

	// change angles smoothly
	const float yaw_diff = UTIL_AngleDiff(pev->ideal_yaw, pev->v_angle.y);
	fTurnSpeed = std::fabs(yaw_diff) / m_fTurnSpeed;
	ChangeAngles(&fTurnSpeed, &pev->ideal_yaw, &pev->v_angle.y, &pev->angles.y);

	const float pitch_diff = UTIL_AngleDiff(pev->idealpitch, pev->v_angle.x);
	fTurnSpeed = std::fabs(pitch_diff) / m_fTurnSpeed;
	ChangeAngles(&fTurnSpeed, &pev->idealpitch, &pev->v_angle.x, &pev->angles.x);

	// reset turn speed
	m_fTurnSpeed = gBotGlobals.m_fTurnSpeed;
	pev->angles.x = -pev->v_angle.x / 3;
	pev->angles.y = pev->v_angle.y;
}

void CBot::touchedWpt()
{
	if (gBotGlobals.IsNS() && m_bFlappedWings)
	{
		bool bLeaderWalking = false;

		if (m_pSquadLeader)
			bLeaderWalking = UTIL_OnGround(&m_pSquadLeader->v);
		//dec_flapWings->train(1.0f);
		m_bFlappedWings = false;

		if ((!bLeaderWalking && DistanceFrom(m_vMoveToVector) < BOT_WAYPOINT_TOUCH_DIST)
			|| (m_iCurrentWaypointFlags & (W_FL_WALL_STICK | W_FL_FLY | W_FL_LADDER)))
		{
			//BotMessage(NULL,0,"%s touched ma wpt",m_szBotName);

			m_pFlyGAVals->setFitness(1000.0f);

			m_pFlyGA->addToPopulation(m_pFlyGAVals->copy());

			if (m_pFlyGA->canPick())
			{
				IIndividual* ind = m_pFlyGA->pick();

				dec_flapWings->setTrained();

				m_pFlyGAVals->freeMemory();
				delete m_pFlyGAVals;

				m_pFlyGAVals = static_cast<CBotGAValues*>(ind);
				m_pFlyGAVals->setFitness(0);

				float x1 = m_pFlyGAVals->get(0);
				float x2 = m_pFlyGAVals->get(1);

				x1 = std::max(x1, 0.01f);
				x2 = std::max(x2, 0.01f);
				x1 = std::min(x1, 0.2f);
				x2 = std::min(x2, 0.2f);

				m_pFlyGAVals->set(0, x1);
				m_pFlyGAVals->set(1, x2);

				//BotMessage(NULL,0,"hold time : %0.4f",m_pFlyGAVals->get(0));
				//BotMessage(NULL,0,"let go time : %0.4f",m_pFlyGAVals->get(1));
			}
			else
			{
				m_pFlyGAVals->clear();
				// custom : lerk hold & flap time
				m_pFlyGAVals->add(RANDOM_FLOAT(0, 0.2f)); // 0
				m_pFlyGAVals->add(RANDOM_FLOAT(0, 0.2f)); // 1

				m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 2
				m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 3
				m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 4
				m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 5
			}
		}
	}
}

void CBot::gotStuck() // Handles the bot being stuck
{
	// Check if the bot is stuck and has a previous waypoint to revert to
	if (m_iCurrentWaypointIndex > 0)
	{
		--m_iCurrentWaypointIndex; // Move to the previous waypoint
	}
	m_bNotFollowingWaypoint = true; // Mark as not following the current waypoint
}

void CBot::WorkMoveDirection()
{
	// Move Direction Related To View Direction!!!

	//float angle;

	float fAngle;

	//Vector vAngle;

	bool bNullMove = false;

	// climbing/trying to climb/flying etc..?
	const eClimbType iCurrentClimbState = GetClimbType();

	if (!m_bNotFollowingWaypoint && iCurrentClimbState == BOT_CLIMB_NONE)
	{
		if (m_iCurrentWaypointIndex == -1)
		{
			/*	if ( !m_bMoveToIsValid )
				{
					if ( !HasCondition(BOT_CONDITION_SEE_SQUAD_LEADER) && DistanceFrom(m_vLowestEnemyCostVec) > BOT_WAYPOINT_TOUCH_DIST )
					{
						if ( UTIL_PointContents(m_vMoveToVector) == CONTENTS_SOLID )
							Duck();

						SetMoveVector(m_vLowestEnemyCostVec);
					}
				}*/
			if (DistanceFrom(m_vMoveToVector) < BOT_WAYPOINT_TOUCH_DIST)
			{
				// reached target, need to work out next move.
				StopMoving();
			}
		}
	}

	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_NS:
	{
		const int iPrevWaypointFlags = WaypointFlags(m_iPrevWaypointIndex);

		bool bLeaderWalking = true;

		if (m_pSquadLeader && HasCondition(BOT_CONDITION_SEE_SQUAD_LEADER))
			bLeaderWalking = UTIL_OnGround(&m_pSquadLeader->v);

		if (m_iCurrentWaypointFlags & W_FL_FLY || iPrevWaypointFlags & W_FL_FLY ||
			m_iCurrentWaypointFlags & W_FL_LADDER || iPrevWaypointFlags & W_FL_LADDER ||
			m_iCurrentWaypointFlags & W_FL_WALL_STICK || iPrevWaypointFlags & W_FL_WALL_STICK ||
			!bLeaderWalking)
		{
			if (m_vMoveToVector.z > pev->absmin.z)
			{
				if ((IsLerk() || IsMarine()) && HasJetPack() && !(m_iCurrentWaypointFlags & W_FL_LADDER))
				{
					if (!onGround())
					{
						m_fPrevFlyHeight = std::max(pev->absmin.z - m_fStartFlyHeight, m_fPrevFlyHeight);

						m_bFlappedWings = true;
					}
					else
					{
						m_fStartFlyHeight = pev->absmin.z;

						if (m_bFlappedWings)
						{
							m_pFlyGAVals->setFitness(m_fPrevFlyHeight);

							IIndividual* newCopy = m_pFlyGAVals->copy();

							m_pFlyGA->addToPopulation(newCopy);

							if (m_pFlyGA->canPick())
							{
								IIndividual* ind = m_pFlyGA->pick();

								dec_flapWings->setTrained();

								m_pFlyGAVals->freeMemory();
								delete m_pFlyGAVals;

								m_pFlyGAVals = static_cast<CBotGAValues*>(ind);
								m_pFlyGAVals->setFitness(0);

								float x1 = m_pFlyGAVals->get(0);
								float x2 = m_pFlyGAVals->get(1);

								x1 = std::max(x1, 0.01f);
								x2 = std::max(x2, 0.01f);
								x1 = std::min(x1, 0.2f);
								x2 = std::min(x2, 0.2f);

								m_pFlyGAVals->set(0, x1);
								m_pFlyGAVals->set(1, x2);
							}
							else
							{
								m_pFlyGAVals->clear();
								// custom : lerk hold & flap time
								m_pFlyGAVals->add(RANDOM_FLOAT(0, 0.2f)); // 0
								m_pFlyGAVals->add(RANDOM_FLOAT(0, 0.2f)); // 1

								m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 2
								m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 3
								m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 4
								m_pFlyGAVals->add(0.3f - RANDOM_FLOAT(0, 6)); // 5
							}
						}

						m_bFlappedWings = false;
						m_fPrevFlyHeight = 0.0f;
					}

					std::vector<ga_value> inputs;

					const float fEnergy = NS_AmountOfEnergy();

					inputs.emplace_back(fEnergy * 0.01f);
					inputs.emplace_back(m_vMoveToVector.z - pev->absmin.z);///(pev->size.z/2));
					inputs.emplace_back(pev->velocity.z);///(pev->maxspeed*0.33));
					inputs.emplace_back(m_pFlyGAVals->get(1));

					dec_flapWings->setWeights(m_pFlyGAVals, 2, 4);

					dec_flapWings->input(inputs);
					dec_flapWings->execute();

					if (fEnergy == 100.0f || (!dec_flapWings->trained() || dec_flapWings->fired()))//(NS_AmountOfEnergy()*0.01 > m_pFlyGAVals->get(2)) )//!dec_flapWings->trained() || dec_flapWings->fired () )
					{
						FlapWings();
						//BotMessage(NULL,0,"%s flappin ma wings",m_szBotName);
					}
					else
					{
						//BotMessage(NULL,0,"%s havin' a rest",m_szBotName);
						StopMoving();

						if (m_CurrentLookTask == BOT_LOOK_TASK_NEXT_WAYPOINT)
							m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;
					}

					inputs.clear();
				}
				// check again
				/*else if ( !(m_iCurrentWaypointFlags & W_FL_LADDER) && (IsMarine() && HasJetPack()) )
				{
					// enough fuel?
					if ( NS_AmountOfEnergy() > 75 )
					{
						// hold in jump most of the time (use jetpack)
						if ( RANDOM_LONG(0,50) > 1 )
							Jump();
					}
					// Don't stop moving If I am trying to shoot an enemy with melee weapon
					else if ( !m_pEnemy || !m_pCurrentWeapon || !m_pCurrentWeapon->IsMelee() )
					{
						// get some jet pack fuel back first
						StopMoving();

						if ( m_CurrentLookTask == BOT_LOOK_TASK_NEXT_WAYPOINT )
							m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;
					}
				}*/
			}
		}
	}
	break;
	case MOD_GEARBOX:
	{
		//w00tguy
		if (iCurrentClimbState == BOT_CLIMB_FLYING && m_CurrentTask && m_iCurrentWaypointIndex != -1) {
			const Vector wapointOri = WaypointOrigin(m_iCurrentWaypointIndex);
			const bool isAboveGrapplePoint = wapointOri.z < pev->origin.z;
			const bool reachedGrapplePoint = (wapointOri - pev->origin).Length() < 96;

			if (reachedGrapplePoint) {
				m_fHoldAttackTime = 0.0f;
			}

			if (!isAboveGrapplePoint && !reachedGrapplePoint) {
				StopMoving();

				const CBotTask grapTask = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, static_cast<int>(GearboxWeapon::GRAPPLE), 0.0f, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
				if (!IsCurrentWeapon(static_cast<int>(GearboxWeapon::GRAPPLE)) && !m_Tasks.HasTask(grapTask)) {
					AddPriorityTask(grapTask);
				}
				else {
					PrimaryAttack();
					m_fHoldAttackTime = gpGlobals->time + 1.0f;
				}
			}
		}
		break;
	}
	default:
		break;
	}

	if (!m_bMoveToIsValid)
	{
		if (iCurrentClimbState == BOT_CLIMB_CLIMBING)
			bNullMove = false;
		else
		{
			// Hasn't got a waypoint or desired vector to move to
			bNullMove = true;

			if (IsMarine() && pev->groundentity)
			{
				if (pev->groundentity->v.iuser3 == AVH_USER3_INFANTRYPORTAL)
					bNullMove = false;
			}
		}
	}

	if ((m_vMoveToVector - pev->origin).Length() < 4) // close enough
		bNullMove = true;
	else if (m_bNotFollowingWaypoint)
		bNullMove = false;
	if (m_pAvoidEntity && m_bMoveToIsValid) // trying to avoid something
		bNullMove = false;

	if (bNullMove || pev->flags & FL_FROZEN)
	{
		m_fMoveSpeed = 0.0f;
		m_fStrafeSpeed = 0.0f;

		if (pev->waterlevel == 3)
			Jump();

		return;
	}

	if (iCurrentClimbState != BOT_CLIMB_NONE)
	{
		if (m_iCurrentWaypointIndex != -1)
		{
			m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;

			if (!IsSkulk())
				m_vMoveToVector = WaypointOrigin(m_iCurrentWaypointIndex);
		}
	}
	/*else if ( IsSkulk() && ((m_vMoveToVector.z - pev->origin.z) > MAX_JUMP_HEIGHT) )
	{
		m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
		m_vMoveToVector = WaypointOrigin(m_iCurrentWaypointIndex);

		pev->button |= IN_FORWARD;
	}*/

	const bool bOnLadder = m_iCurrentWaypointFlags & W_FL_LADDER;
	// better ladder handling, man...
	if (m_iCurrentWaypointIndex != -1 && bOnLadder && IsLerk())
	{
		if (WaypointOrigin(m_iCurrentWaypointIndex).z > pev->origin.z)
		{
			m_fMoveSpeed = 0.0f;
			m_fStrafeSpeed = 0.0f;

			return;
		}
	}

	/*	else if ( bOnLadder && (m_iPrevWaypointIndex != -1) )
		{
		// better ladder climbing???
			Vector vMoveTo;
			Vector vComp;
			Vector vWptOrigin = WaypointOrigin(m_iCurrentWaypointIndex);
			Vector vTemp = WaypointOrigin(m_iPrevWaypointIndex);

			vTemp.z = vWptOrigin.z;
			vComp = (vWptOrigin - vTemp).Normalize();

			// make sure we WALK INTO the ladder ALWAYS
			// by finding the component from our previous waypoint.
			vMoveTo = (vWptOrigin+(vComp*32));

			fAngle = UTIL_YawAngleBetweenOrigin(pev,vMoveTo);
		}
		else*/

	if (m_pCurrentWeapon && m_pCurrentWeapon->IsMelee())
		m_pAvoidEntity = nullptr;

	if (m_pAvoidEntity)
	{
		if (m_fAvoidTime <= gpGlobals->time)
		{
			const bool bEnemy = IsEnemy(m_pAvoidEntity);
			if (bEnemy)
			{
				if (m_pAvoidEntity->v.velocity.x || m_pAvoidEntity->v.velocity.y)
				{
					// leave some space to walk by (my size plus a bit)
					m_vAvoidMoveTo = ((m_vMoveToVector - pev->origin).Normalize() + (pev->origin - EntityOrigin(m_pAvoidEntity)).Normalize()) * (pev->size.Length2D() * 1.1f);
					m_vAvoidMoveTo = pev->origin + m_vAvoidMoveTo;
					m_vAvoidMoveTo.z = pev->origin.z;

					// check again in 0.2 seconds...
					m_fAvoidTime = gpGlobals->time + 0.2f;
				}
			}
		}

		// avoiding enemy?
		if (m_fAvoidTime > gpGlobals->time)
			fAngle = UTIL_YawAngleBetweenOrigin(pev, m_vAvoidMoveTo); // move around enemy related to waypoint
		else
			fAngle = UTIL_GetAvoidAngle(m_pEdict, EntityOrigin(m_pAvoidEntity));
	}
	else
	{
		Vector vRound;

		// Strategy: round a building or a standing vehicle in the way, by the boxes of all that stands near (Detour, CHANGE 63); with
		// rcbot_st_detour 0 by what it meets (CHANGE 58)
		if (CVAR_GET_FLOAT("rcbot_st_detour") > 0.0f)
			fAngle = UTIL_YawAngleBetweenOrigin(pev, Detour(m_vMoveToVector));
		else if (gBotGlobals.IsMod(MOD_TS) && iCurrentClimbState == BOT_CLIMB_NONE && StratOn() &&
			StratRound(m_pEdict, m_vMoveToVector, m_pBlockingDoor, vRound))
			fAngle = UTIL_YawAngleBetweenOrigin(pev, vRound);
		else
			fAngle = UTIL_YawAngleBetweenOrigin(pev, m_vMoveToVector);
	}

	if (pev->waterlevel > 0)
	{
		if (m_fUpTime < gpGlobals->time)
		{
			if (m_vMoveToVector.z < pev->origin.z)
			{
				m_fUpSpeed = -m_fMaxSpeed;
			}
			else if (m_vMoveToVector.z > pev->origin.z)
			{
				m_fUpSpeed = m_fMaxSpeed;
			}
		}

		// If bot is trying to get back on land, decrease the up speed to water accelerate
		if (m_fUpSpeed > 0)
		{
			if (UTIL_PointContents(m_vMoveToVector) != CONTENTS_WATER)
			{
				pev->button &= ~IN_JUMP;
				m_fUpSpeed = m_vMoveToVector.z - pev->origin.z;

				m_fUpSpeed = std::min(m_fUpSpeed, m_fMaxSpeed);
			}
		}
	}
	// skulk wanting to climb?
	else if (IsSkulk() && iCurrentClimbState != BOT_CLIMB_NONE)
	{
		// use up-speed
		if (m_vMoveToVector.z < pev->origin.z)
		{
			m_fUpSpeed = -m_fMaxSpeed;
		}
		else if (m_vMoveToVector.z + pev->size.z / 2 > pev->origin.z)
		{
			m_fUpSpeed = m_fMaxSpeed;
		}
	}

	UTIL_FixFloatAngle(&fAngle);

	// botmans code! (me maths suxorz...sorta)
	const float radians = fAngle * static_cast<float>(M_PI) / 180.0f; // degrees to radians
	const float flMove = std::cos(radians);
	const float flSide = std::sin(radians);
	//

	/* // <-- add extra slash to uncomment this code
	// Spread the angle onto a scale from -1 to 1 (-1 being left, 1 being right)
	flSide = fAngle;

	if ( flSide < -90.0f )
	{
		while (flSide < -90.0f)
			flSide+=90.0f;

		flSide = -90.0f - flSide;
	}

	if ( flSide > 90.0f )
	{
		while (flSide > 90.0f)
			flSide-=90.0f;

		flSide = 90.0f - flSide;
	}

	flSide/=90.0f;

	// wrap angle onto a scale for -1 being backwards and 1 being forwards
	// Flip scale for forward/back

	if( fAngle >= 0.0f )
		flMove = 1 - (fAngle/90.0f);
	else
		flMove = 1 + (fAngle/90.0f);

	if( flMove < -1.0f )
		flMove += 1.0f;
	else if ( flMove  > 1.0f )
		flMove -= 1.0f;

	//*/

	m_fMoveSpeed = m_fIdealMoveSpeed * flMove;

	// dont want this to override strafe speed if we're trying
	// to strafe to avoid a wall for instance.
	if (m_fStrafeTime < gpGlobals->time)
		m_fStrafeSpeed = m_fIdealMoveSpeed * flSide;

	if (iCurrentClimbState == BOT_CLIMB_CLIMBING && !IsSkulk())//|| (IsSkulk()&&(iCurrentClimbState == BOT_CLIMB_NOT_TOUCHING)) )
	{
		// need to hold in forward button to make bot move on ladder
		pev->button |= IN_FORWARD;
	}

	float fMoveSpeed = m_fMoveSpeed;
	float fStrafeSpeed = m_fStrafeSpeed;

	if (fMoveSpeed < 0.0f)
		fMoveSpeed = -fMoveSpeed;
	if (fStrafeSpeed < 0.0f)
		fStrafeSpeed = -fStrafeSpeed;

	// moving less than 1.0 units/sec? just stop to
	// save bot jerking around..
	if (fMoveSpeed < 1.0f)
		m_fMoveSpeed = 0.0f;
	if (fStrafeSpeed < 1.0f)
		m_fStrafeSpeed = 0.0f;

	if (gBotGlobals.IsMod(MOD_HL_RALLY))
	{
		const float fSpeed = pev->velocity.Length2D();

		if (m_iGear < 5)
		{
			if (fSpeed < m_fIdealMoveSpeed)
			{
				FakeClientCommand(m_pEdict, "gearup");
				m_iGear++;
			}
		}

		if (m_iGear > 2)
		{
			if (fSpeed < m_fIdealMoveSpeed)
			{
				FakeClientCommand(m_pEdict, "geardown");
				m_iGear--;
			}
		}

		// go into reverse!!!
		if (m_iGear > -1)
		{
			if (m_fMoveSpeed < 0.0f)
			{
				FakeClientCommand(m_pEdict, "geardown");
				m_iGear--;

				m_fMoveSpeed = -m_fMoveSpeed;
			}
		}
	}
}

bool CBot::CanPickup(const edict_t* pPickup) const
{
	// if entity can be picked up by player return true,
	if (pPickup == nullptr)
		return false;

	if (m_fPickupItemTime > gpGlobals->time)
		return false;

	if (pPickup->v.effects & EF_NODRAW)
		return false;

	if (pPickup->v.origin.z > pev->origin.z + MAX_JUMP_HEIGHT)
		return false;
	// too high up

	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_NS:
		if (IsMarine())
		{
			return pPickup->v.iuser3 == AVH_USER3_MARINEITEM;
		}
		break;
	case MOD_BUMPERCARS:
		if (std::strcmp("item_powerup", STRING(pPickup->v.netname)) == 0)
			return true;
		break;
		/*case MOD_TFC:
		{
			char* szClassname = const_cast<char*>(STRING(pPickup->v.classname));

			if (pev->playerclass == TFC_CLASS_ENGINEER)
			{
				if (FStrEq(szClassname, "weaponbox"))
					return true;
			}
			if (std::strncmp(szClassname, "item_armor", 10) == 0)
			{
				if (pev->armorvalue < UTIL_TFC_getMaxArmor(m_pEdict))
					return true;
			}
			else if (FStrEq(szClassname, "item_healthkit"))
				return pev->health < pev->max_health;
			else if (gBotGlobals.TFC_IsAvailableFlag(pPickup, pev->team))
				return true;
		}
		break;*/
	case MOD_RC:
	case MOD_RC2:
		/*case MOD_SVENCOOP:
		{
			char* szClassname = const_cast<char*>(STRING(pPickup->v.classname));

			// i can pick up weapons...
			if (std::strncmp(szClassname, "weapon_", 7) == 0)
			{
				if (!m_Weapons.HasWeapon(m_pEdict, szClassname))
					return true;
			}
			else if (std::strncmp(szClassname, "item_", 5) == 0)
			{
				if (FStrEq(&szClassname[5], "healthkit"))
					return pev->health < pev->max_health;
				else if (FStrEq(&szClassname[5], "longjump"))
				{
					// if bot doesnt have the longjump then pick it up.
					// otherwise, ignore it
					return !m_bHasLongJump;
				}
			}

			// ammo....?
		}
		break;*/
	case MOD_DMC:
	{
		const char* szClassname = const_cast<char*>(STRING(pPickup->v.classname));

		// quad damage etc..
		if (std::strncmp(szClassname, "item_artifact", 13) == 0)
			return true;
	}
	break;
	case MOD_TS:
	{
		const char* szClassname = const_cast<char*>(STRING(pPickup->v.classname));

		// quad damage etc.. but not when the server has switched them off, or bots
		// spend the round walking to pickups they are not allowed to have; nor while
		// tsm_bot_powerups keeps the bots off them (BotPowerupsAllowed, CHANGE 10).
		if (std::strncmp(szClassname, "ts_powerup", 10) == 0)
			return BotPowerupsAllowed();
		if (std::strcmp(szClassname, "ts_groundweapon") == 0 && CVAR_GET_FLOAT("rcbot_kit_only") <= 0.0f)
			return true;
		// a weapon somebody let go of or had knocked out of his hands (TS's WorldGun, taken with USE, which this task presses near it):
		// only while the bot holds nothing, or a gun with no round in it and none to load, so a disarmed bot goes back for a gun lying
		// near it and else fights with what it carries (GetBestWeaponId passes over the empty ones; one whose clip is empty is
		// reloaded) (CHANGE 24)
		// With rcbot_kit_only that goes for the guns of the map's making as well (CHANGE 37)
		if (std::strcmp(szClassname, "WorldGun") == 0 || std::strcmp(szClassname, "ts_groundweapon") == 0)
			return !pev->weaponmodel || !*STRING(pev->weaponmodel) || m_Hand.wasSpent;   // (CHANGE 45)
	}
	break;
	default:
		return false;
	}

	return false;
}

bool CBot::Touch(edict_t* pentTouched)
{
	const entvars_t* pentTouchedpev = &pentTouched->v;

	char* szClassname = const_cast<char*>(STRING(pentTouched->v.classname));

	// to avoid sticking to other bots..
	/*if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_UNSTICK))
	{
		// dont jump while holding minigun (forces bot to drop minigun)
		if (!IsHoldingMiniGun() && m_fMoveSpeed && pentTouchedpev->flags & FL_FAKECLIENT && pev->flags & FL_ONGROUND
			&& pentTouchedpev->flags & FL_ONGROUND && !IsOnLadder() && pev->groundentity != pentTouched)
		{
			if (!m_CurrentTask || m_CurrentTask->Task() != BOT_TASK_HUMAN_TOWER)
			{
				if (RANDOM_LONG(0, 1))
				{
					JumpAndDuck();
				}
				else
				{
					pev->button &= ~IN_JUMP;
					pev->button &= ~IN_DUCK;
				}
			}
		}
	}*/

	if (pentTouched->v.solid == SOLID_TRIGGER)
	{
		// update our long jump state so we know we have it
		if (std::strcmp(szClassname, "item_longjump") == 0)
			m_bHasLongJump = true;
		else if (!m_bHasFlag && std::strcmp(szClassname, "item_tfgoal") == 0)
			m_bHasFlag = true;
		else if (!m_bHasFlag && std::strcmp(szClassname, "item_ctfflag") == 0)
		{
			m_bHasFlag = true;
#ifdef RCBOT_META_BUILD
			MDLL_Touch(pentTouched, m_pEdict);
#else
			extern DLL_FUNCTIONS other_gFunctionTable;

			(*other_gFunctionTable.pfnTouch)(pentTouched, m_pEdict);
#endif
			if (pentTouched->v.owner == m_pEdict)
			{
				m_Tasks.FlushTasks();
				m_bHasFlag = true;
				m_stBotPaths.Destroy();

				m_pFlag = pentTouched;
			}

			return true;
		}
	}

	if (gBotGlobals.IsDebugLevelOn(BOT_DEBUG_TOUCH_LEVEL))
		DebugMessage(BOT_DEBUG_TOUCH_LEVEL, nullptr, 0, "Touch() %s touched %s", m_szBotName, szClassname);

	// touched the thing i want to pick up
	if (m_pPickupEntity == pentTouched)
	{
		if ((m_CurrentTask = m_Tasks.CurrentTask()) != nullptr)
		{
			if (m_CurrentTask->Task() == BOT_TASK_PICKUP_ITEM &&
				m_CurrentTask->TaskEdict() == m_pPickupEntity)
			{
				m_Tasks.FinishedCurrentTask();
			}
		}

		m_fPickupItemTime = gpGlobals->time + RANDOM_FLOAT(5.0f, 10.0f);

		m_pPickupEntity = nullptr;

		return false;
	}

	if (pentTouched->v.solid != SOLID_TRIGGER)
	{
		constexpr bool bIsMoving = false;
		const bool bIsDoor = std::strncmp(szClassname, "func_door", 9) == 0 || std::strncmp(szClassname, "func_plat", 9) == 0;

		if (bIsDoor)
		{
			if (bIsMoving == BotFunc_EntityIsMoving(pentTouchedpev))
				m_fLastSeeWaypoint = 0;
		}

		const bool bUsingLift = m_Tasks.HasSchedule(BOT_SCHED_USE_LIFT);

		if (bIsDoor && m_iCurrentWaypointIndex != -1)
		{
			// not still trying to use a lift
			if (pentTouched->v.movedir.z)
			{
				// traceline spammage
				if (WaypointOrigin(m_iCurrentWaypointIndex).z > GetGunPosition().z + MAX_JUMP_HEIGHT || !FVisible(m_vMoveToVector))
				{
					if (edict_t* pBestTarget = BotFunc_FindNearestButton(pev->origin, &pentTouched->v))
					{
						const int iNewScheduleId = m_Tasks.GetNewScheduleId();

						if constexpr (false)
							// lift is already moving, dont need to press the button anymore
							// remove the lift schedule
						{
							m_Tasks.FinishSchedule(BOT_SCHED_USE_LIFT);
						}
						else if (!bUsingLift)
							// Add the lift schedule
						{
							AddPriorityTask(CBotTask(BOT_TASK_USE, iNewScheduleId, pBestTarget));
							AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pBestTarget));
							m_Tasks.GiveSchedIdDescription(iNewScheduleId, BOT_SCHED_USE_LIFT);
							m_Tasks.SetTimeToCompleteSchedule(iNewScheduleId, RANDOM_FLOAT(10.0f, 15.0f));
						}
					}
					else
					{
						const float fRange = pentTouched->v.size.Length2D();

						const int iWpt = WaypointFindNearestGoal(GetGunPosition(), m_pEdict, fRange, -1, W_FL_LIFT, &m_FailedGoals);

						if (iWpt != -1)
						{
							char* szClassnames[3] = { "func_button","button_target","func_rot_button" };

							if (edict_t* pButton = UTIL_FindNearestEntity(szClassnames, 3, WaypointOrigin(iWpt), fRange, true))
							{
								const int iScheduleId = m_Tasks.GetNewScheduleId();

								const CBotTask* pCurrentTask = m_Tasks.CurrentTask();
								CBotTask CurrentTask = CBotTask(BOT_TASK_NONE);

								if (pCurrentTask)
									CurrentTask = *pCurrentTask;

								m_Tasks.FlushTasks();

								//AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,
								AddTask(CBotTask(BOT_TASK_FIND_PATH, iScheduleId, pButton));
								AddTask(CBotTask(BOT_TASK_USE, iScheduleId, pButton));

								if (CurrentTask.Task() != BOT_TASK_NONE)
									AddTask(CurrentTask);

								m_Tasks.GiveSchedIdDescription(iScheduleId, BOT_SCHED_USE_LIFT);
							}
						}
					}
				}
			}
		}

		if (bIsDoor)
		{
			if constexpr (false)
			{
				bool bWait = true;

				if (m_iCurrentWaypointIndex != -1)
				{
					if (FVisible(WaypointOrigin(m_iCurrentWaypointIndex)))
					{
						float fZcomp = m_vMoveToVector.z - pev->origin.z;

						if (fZcomp < 0)
							fZcomp = -fZcomp;

						bWait = fZcomp >= 36;
					}
				}

				if (bWait)
				{
					if ((EntityOrigin(pentTouched) - pev->origin).Length2D() > pentTouchedpev->size.Length2D() / 3)
					{
						const Vector vPentOrigin = EntityOrigin(pentTouched);
						SetMoveVector(vPentOrigin);
					}
					else
					{
						StopMoving();
					}
				}
			}
			else
			{
				// Use only door
				if (gBotGlobals.IsMod(MOD_DMC) && (pentTouched->v.health > 0 || pentTouched->v.spawnflags & 256))
				{
					const Vector vOrigin = EntityOrigin(pentTouched);

					// If the door is blocking a path I can't walk by..
					if (vOrigin.z > pev->absmin.z + 16)
					{
						const CBotTask UseTask = CBotTask(BOT_TASK_USE, 0, pentTouched, -1);

						if (!m_Tasks.HasTask(UseTask))
							AddPriorityTask(UseTask);
					}
				}
			}
		}
	}

	// touching a hurt that hurst me (doesnt give health...)
	/*if ( (std::strcmp(szClassname,"trigger_hurt") == 0) && (pentTouched->v.dmg > 0) && (!m_pEnemy))
	{
		m_pAvoidEntity = pentTouched; // avoid it...
	}*/

	return false;
}

bool BotFunc_EntityIsMoving(const entvars_t* pev)
{
	const Vector velocity = pev->velocity;
	const Vector avelocity = pev->avelocity;

	return velocity.x || velocity.y || velocity.z ||
		avelocity.x || avelocity.y || avelocity.z;
}

void CBot::Blocked(const edict_t* pentBlocked)
{
	char* szClassname = const_cast<char*>(STRING(pentBlocked->v.classname));

	const entvars_t* pentBlockedpev = &pentBlocked->v;

	if (pentBlockedpev->flags & FL_WORLDBRUSH && pentBlockedpev->velocity.z)
	{
		this->m_bKill = true;
	}

	if (gBotGlobals.IsDebugLevelOn(BOT_DEBUG_BLOCK_LEVEL))
		DebugMessage(BOT_DEBUG_BLOCK_LEVEL, nullptr, 0, "Block() %s blocked by %s", szClassname, m_szBotName);
}

/*void CBot :: workButtons ()
{
}*/

bool CBot::hasBlink() const
{
	return m_Weapons.HasWeapon(m_pEdict, static_cast<int>(NSWeapon::BLINK));
}

void CBot::RunPlayerMove()
{
	UpdateMsec();

	//Fix by w00tguy https://github.com/wootguy/rcbot/commit/e3ebac2372b8639f8a2d56f51b32bc7bdb3543ea
	constexpr int MIN_MSEC_THRESHOLD = 10;

	if (m_iMsecVal < MIN_MSEC_THRESHOLD) {
		return; // wait for more time to pass to prevent slow motion at high framerates
	}

	m_fLastCallRunPlayerMove = gpGlobals->time;

	UTIL_FixAngles(&pev->angles);
	UTIL_FixAngles(&pev->v_angle);

	if (m_iCurrentWaypointFlags & W_FL_STAY_NEAR)
	{
		m_fIdealMoveSpeed = m_fMaxSpeed / 2;
	}
	else
		m_fIdealMoveSpeed = m_fMaxSpeed;

	//
	// If duck and jump times are in range then duck or jump!
	//{{
	// dont want skulks to accidently fall off walls (crouch lets them unwall stick)
	if ((!IsSkulk() && m_iCurrentWaypointFlags & W_FL_CROUCH) || (m_fStartDuckTime <= gpGlobals->time && m_fEndDuckTime > gpGlobals->time))
	{
		Duck();
	}

	if (m_fStartJumpTime <= gpGlobals->time && m_fEndJumpTime > gpGlobals->time) {
		Jump();
	}
	//}}

	if (m_fHoldAttackTime > gpGlobals->time) {
		PrimaryAttack();
	}
	/*if (gBotGlobals.IsMod(MOD_TFC))
	{
		if (m_iGrenadeHolding && m_fGrenadePrimeTime <= gpGlobals->time)
		{
			if (m_iGrenadeHolding == 1)
			{
				//	FakeClientCommand(m_pEdict,"+gren1");
				FakeClientCommand(m_pEdict, "-gren1");
			}
			else if (m_iGrenadeHolding == 2)
			{
				//	FakeClientCommand(m_pEdict,"+gren2");
				FakeClientCommand(m_pEdict, "-gren2");
			}
		}
	}*/

	CoverMove();   // (CHANGE 51)
	DodgeMove();   // (CHANGE 56)
	FireMove();    // (CHANGE 63)
	ApartMove();   // (CHANGE 65)
	FollowLog();
	MarchMove();   // (CHANGE 66)

	// A roaming citizen walks (CHANGE 8), and runs only while it fights, a faction's bot also as RoamRuns says (CHANGE 21). The next frame's move is
	// worked out from the walk, and this one is held to it as well, whatever set it (getting
	// unstuck strafes at full speed): the forward and side moves together are what a player's walk
	// key leaves of his. While it is alive it never jumps, ducks, stunts or uses, fires only while
	// it fights, and reloads only as an insurgent -- the dead keep the presses that bring them back.
	if (IsRoamer())
	{
		const RoamSettings& roam = RoamNow();
		const bool bFighting = m_pEnemy != nullptr;

		if (!bFighting && !RoamRuns())
		{
			const float fWalk = m_pRoamSeeks != nullptr ? roam.fWalk * ROAM_WALKUP_HURRY : roam.fWalk;
			const float fMove = std::sqrt(m_fMoveSpeed * m_fMoveSpeed + m_fStrafeSpeed * m_fStrafeSpeed);

			m_fIdealMoveSpeed = fWalk;

			if (fMove > fWalk)
			{
				m_fMoveSpeed *= fWalk / fMove;
				m_fStrafeSpeed *= fWalk / fMove;
			}
		}

		if (IsAlive())
		{
			int iNever = IN_ALT1 | IN_USE | IN_JUMP | IN_DUCK;

			if (!bFighting)
				iNever |= IN_ATTACK | IN_ATTACK2;
			if (!RoamFightsArmed())
				iNever |= IN_RELOAD;

			pev->button &= ~iNever;
		}
	}

	//TODO: Don't convert `pev->button` and `pev->impulse` into C++ casts
	//otherwise TS bots won't stunt dive [APG]RoboCop[CL]
	(*g_engfuncs.pfnRunPlayerMove)(m_pEdict, pev->angles, m_fMoveSpeed, m_fStrafeSpeed, m_fUpSpeed, pev->button,
		pev->impulse, m_iMsecVal);
}

void CBot::ThrowGrenade(const edict_t* pEnemy, int preference, const bool bDontPrime)
{
	// choose error
	const float gren_speed = RANDOM_FLOAT(330.0f, 390.0f);
	const float dist = DistanceFromEdict(pEnemy);
	float ftime = dist / gren_speed;

	// wont reach before exploding
	if (!bDontPrime && ftime > 3.909f)
		return;

	if (!bDontPrime)
	{
		ftime = std::max(ftime, 0.4f);

		ftime = 3.909f - ftime;
	}
	else
		ftime = 0.1f;

	// time to hold grenade before releasing
	m_fGrenadePrimeTime = gpGlobals->time + ftime;

	if (preference == 0)
		preference = RANDOM_LONG(1, 2);

	/// TFC
	/*if (preference == 1)
	{
		FakeClientCommand(m_pEdict, "+gren1");
		m_iGrenadeHolding = 1;
	}
	else
	{
		FakeClientCommand(m_pEdict, "+gren2");
		m_iGrenadeHolding = 2;
	}*/

	if (dist < 200.0f)
	{
		RunForCover(EntityOrigin(pEnemy), true);
	}
}

bool CBot::ThrowingGrenade() const
{
	return m_iGrenadeHolding && m_fGrenadePrimeTime > gpGlobals->time;
}

void CBot::UpdateMsec()
{
	m_iMsecVal = static_cast<unsigned char>((gpGlobals->time - m_fLastCallRunPlayerMove) * 1000);

    m_iMsecVal = std::min(m_iMsecVal, static_cast<decltype(m_iMsecVal)>(255));
}

edict_t* CBot::FindEnemy()
// Search the bot visibles for a good enemy
// ie. nearby and isn't running fast..
{
	const edict_t* pOldEnemy = m_pEnemy;
	// If bot is shooting a structure in NS
	// keep looking for more important structures to shoot
	// OR more importantly other players
	if (m_pEnemy && m_fNextGetEnemyTime < gpGlobals->time)
	{
		if (gBotGlobals.IsNS())
		{
			if (EntityIsAlienStruct(m_pEnemy) || EntityIsMarineStruct(m_pEnemy))
			{
				pOldEnemy = m_pEnemy;
				m_pEnemy = nullptr;

				m_fNextGetEnemyTime = gpGlobals->time + RANDOM_FLOAT(0.75f, 1.25f);
			}
		}
		else if (gBotGlobals.IsMod(MOD_TS))
		{
			pOldEnemy = m_pEnemy;
			m_pEnemy = nullptr;

			m_fNextGetEnemyTime = gpGlobals->time + RANDOM_FLOAT(0.75f, 1.25f);
		}
	}

	if (m_pEnemy == nullptr)
	{
		// Set up priorities for enemies
		// i.e. which enemies to choose first
		int iBestPriority = 0;

		float fBestFitness = 0;

		//dataStack<edict_t*> tempStack;

		edict_t* pEntity;

		// search list of visibles
		//tempStack = m_stBotVisibles;

		m_pVisibles->resetIter();
		//return NULL;

		// Strategy (CHANGE 29): the other side's buildings are shot only when no other enemy is in sight, the nearest first; the one
		// shot last is not passed over, as the other enemies are when TS looks again
		const bool bStrat = gBotGlobals.IsMod(MOD_TS) && StratOn();
		edict_t* pBuilding = nullptr;
		float fBuilding = 0.0f;
		const bool bRocket = bStrat && RocketReady();   // a loaded launcher: vehicles first (CHANGE 38)
		const float fReach = bStrat ? fight::reachOf(HandRead().type) : 0.0f;
		edict_t* pVehicle = nullptr;
		float fVehicle = 0.0f;
		const edict_t* pOrdered = bStrat ? StratAttackTarget(ENTINDEX(m_pEdict)) : nullptr;
		const edict_t* pHelp = bStrat ? CmdHelp(ENTINDEX(m_pEdict)) : nullptr;   // whom its leader shoots at (CHANGE 65)
		edict_t* pGunner = nullptr;   // the nearest vehicle with somebody who can be shot: before any building (CHANGE 60)
		float fGunner = 0.0f;

		while ((pEntity = m_pVisibles->nextVisible()) != nullptr)//!tempStack.IsEmpty() )
		{
			//pEntity = tempStack.ChooseFromStack();

			if (bStrat && pEntity != m_pBlockingDoor && (std::strcmp(STRING(pEntity->v.classname), "st_building") == 0 || StratIsVehicle(pEntity)))
			{
				if (IsEnemy(pEntity))
				{
					const float fDistance = DistanceFromEdict(pEntity);

					// with a gun: a building it was sent for, one that shoots, a vehicle; another only near by (CHANGE 63)
					if (fight::worthRounds(fDistance, bRocket) && (bRocket || fDistance <= fight::BUILDING_NEAR || StratIsVehicle(pEntity) ||
						pEntity == pOrdered || pEntity == pHelp) && (pBuilding == nullptr || fDistance < fBuilding))
					{
						pBuilding = pEntity;
						fBuilding = fDistance;
					}

					if (bRocket && StratIsVehicle(pEntity) && (pVehicle == nullptr || fDistance < fVehicle))
					{
						pVehicle = pEntity;
						fVehicle = fDistance;
					}

					Vector vAt;

					if (StratIsVehicle(pEntity) && (pGunner == nullptr || fDistance < fGunner) && StratGunnerAt(pEntity, GetGunPosition(), m_pEdict, vAt))
					{
						pGunner = pEntity;
						fGunner = fDistance;
					}
				}

				continue;
			}

			if (pEntity == pOldEnemy && pEntity != pHelp)
				continue;

			// a man or a soldier farther off than the gun in its hand fights (bot_fight.h)
			if (fReach > 0.0f && (pEntity->v.flags & (FL_CLIENT | FL_MONSTER)) != 0 && DistanceFromEdict(pEntity) > fReach)
				continue;

			if (IsEnemy(pEntity))
			{
				const float fDistance = DistanceFromEdict(pEntity);
				////
				// try to go behind enemy if spy for knife attack
				/*if (gBotGlobals.IsMod(MOD_TFC))
				{
					if (pev->playerclass == TFC_CLASS_SPY)
					{
						if (m_bIsDisguised)
						{
							if (pEntity->v.flags & FL_MONSTER)
							{
								if (fDistance > 400.0f)
									continue;
							}
							else if (fDistance > 100.0f)
								continue;
							else if (BotFunc_FInViewCone(&pev->origin, pEntity))
								continue;
						}
					}
				}*/

				// default enemy priority
				int iPriority = 10;

				const entvars_t* pEnemypev = &pEntity->v;

				CBotReputation* pRep = nullptr;

				if (pEnemypev->flags & FL_CLIENT)
				{
					if (const CClient* pEnemyClient = gBotGlobals.m_Clients.GetClientByEdict(pEntity))
					{
						pRep = this->m_Profile.m_Rep.GetRep(pEnemyClient->GetPlayerRepId());

						if (pRep)
						{
							const int iRep = pRep->CurrentRep();

							// add higher priority depending on bad reputation
							iPriority = BOT_MAX_REP - iRep;
						}
					}
				}

				const float fFitness = fDistance + pEnemypev->velocity.Length();

				const char* szClassname = const_cast<char*>(STRING(pEnemypev->classname));

				if (std::strcmp("func_breakable", szClassname) == 0 || pEntity == m_pBlockingDoor)
				{
					// breakables are less priority than enemy monsters/players etc.
					iPriority = 5;
				}

				switch (gBotGlobals.m_iCurrentMod)
				{
				case MOD_NS:
					// lower priorities for structures.
					if (EntityIsAlienStruct(pEntity))
					{
						// always shoot hive regardless of other players
						// (hive has higher priority than players : 10)
						if (pEntity->v.iuser3 == AVH_USER3_HIVE)
							iPriority = 11;
						else
							iPriority = 8;
					}
					else if (EntityIsMarineStruct(pEntity))
						iPriority = 8;
					break;
					/*case MOD_GEARBOX: //TODO: Allow bots to focus attacking capper [APG]RoboCop[CL]
					if (pEntity->v.flags & FL_CLIENT)
					{
						// flag carrier
						if (m_bHasFlag(pEntity))
							iPriority = 12;
					}
					break;*/
					/*case MOD_TFC:
						// Teleporter/disp/sentry gun (quick check)
						if (pEntity->v.flags & FL_MONSTER)
							iPriority = 12;
						else if (pEntity->v.flags & FL_CLIENT)
						{
							// flag carrier
							if (UTIL_TFC_PlayerHasFlag(pEntity))
								iPriority = 13;
							else if (pev->playerclass == pEntity->v.playerclass)
								iPriority = 11;
						}
						break;*/
				default:
					break;
				}

				// whom its leader shoots at comes before anybody else (CHANGE 65)
				if (pEntity == pHelp)
				{
					m_pEnemy = pEntity;
					m_pEnemyRep = pRep;
					fBestFitness = -1.0f;
					iBestPriority = 100000;
					continue;
				}

				if (iPriority >= iBestPriority && (!m_pEnemy || fFitness < fBestFitness))
				{
					m_pEnemy = pEntity;
					fBestFitness = fFitness;
					m_pEnemyRep = pRep;

					// update best priority
					iBestPriority = iPriority;
				}
			}
		}

		// Strategy (CHANGE 29): a building of the other side when nothing else is in sight; at an ATTACK post, the building it was
		// sent for, in clear sight
		if (pVehicle != nullptr && (m_pEnemy == nullptr || !mech::menFirst(DistanceFromEdict(m_pEnemy), true)))
		{
			m_pEnemy = pVehicle;
			m_pEnemyRep = nullptr;
		}

		// one within reach of the gun in its hand (bot_fight.h)
		if (m_pEnemy == nullptr && pGunner != nullptr && (fReach <= 0.0f || fGunner <= fReach))
			m_pEnemy = pGunner;

		if (m_pEnemy == nullptr && pBuilding != nullptr)
			m_pEnemy = pBuilding;

		if (m_pEnemy == nullptr && bStrat)
		{
			edict_t* pPost = StratAttackTarget(ENTINDEX(m_pEdict));

			if (pPost != nullptr && IsEnemy(pPost) && DistanceFromEdict(pPost) <= BOT_VIEW_DISTANCE &&
				fight::worthRounds(DistanceFromEdict(pPost), bRocket) && FVisible(pPost))
				m_pEnemy = pPost;
		}

		// The breakable door in the way, when nothing else is a target: the visibles scan can miss a
		// door the bot stands against (its middle out of the view cone), so it is not left to list it.
		if (m_pEnemy == nullptr && m_pBlockingDoor != nullptr && IsEnemy(m_pBlockingDoor))
			m_pEnemy = m_pBlockingDoor;

		if (m_pEnemy)
		{
			m_Tasks.RemoveSimilarTask(BOT_TASK_NORMAL_ATTACK);
			AddPriorityTask(CBotTask(BOT_TASK_NORMAL_ATTACK, m_Tasks.GetNewScheduleId(), m_pEnemy));

			EnemyFound(m_pEnemy);
		}
	}

	/*if (m_pEnemy)
	{
		if (gBotGlobals.IsMod(MOD_TFC) && pev->playerclass == TFC_CLASS_DEMOMAN && m_bPlacedPipes)
		{
			if ((EntityOrigin(m_pEnemy) - m_vPipeLocation).Length() < 200)
			{
				SecondaryAttack();
				m_bPlacedPipes = false;
			}
		}
	}

		// if something mucked up
		if ( gBotGlobals.IsNS() )
		{
			if ( m_pEnemy )
			{
				m_CurrentTask = m_Tasks.CurrentTask();

				if ( !m_CurrentTask )
					AddPriorityTask(CBotTask(BOT_TASK_NORMAL_ATTACK,m_Tasks.GetNewScheduleId(),m_pEnemy));
			}
		}
	*/
	return m_pEnemy;
}

bool EntityIsMarine(edict_t* pEdict)
{
	switch (pEdict->v.iuser3)
	{
	case AVH_USER3_MARINE_PLAYER:
		return true;
	default:
		break;
	}

	return EntityIsMarineStruct(pEdict);
}

bool EntityIsMarineStruct(const edict_t* pEdict)
{
	switch (pEdict->v.iuser3)
	{
	case AVH_USER3_COMMANDER_STATION:
	case AVH_USER3_TURRET_FACTORY:
	case AVH_USER3_ARMORY:
	case AVH_USER3_ADVANCED_ARMORY:
	case AVH_USER3_ARMSLAB:
	case AVH_USER3_PROTOTYPE_LAB:
	case AVH_USER3_OBSERVATORY:
	case AVH_USER3_CHEMLAB:
	case AVH_USER3_MEDLAB:
	case AVH_USER3_NUKEPLANT:
	case AVH_USER3_TURRET:
	case AVH_USER3_SIEGETURRET:
	case AVH_USER3_RESTOWER:
	case AVH_USER3_PLACEHOLDER:
	case AVH_USER3_INFANTRYPORTAL:
	case AVH_USER3_NUKE:
	case AVH_USER3_PHASEGATE:
	case AVH_USER3_ADVANCED_TURRET_FACTORY:
		return true;
	default:
		break;
	}

	return false;
}

bool EntityIsAlien(edict_t* pEdict)
{
	switch (pEdict->v.iuser3)
	{
	case AVH_USER3_ALIEN_PLAYER1:
	case AVH_USER3_ALIEN_PLAYER2:
	case AVH_USER3_ALIEN_PLAYER3:
	case AVH_USER3_ALIEN_PLAYER4:
	case AVH_USER3_ALIEN_PLAYER5:
	case AVH_USER3_ALIEN_EMBRYO:
		return true;
	default:
		break;
	}
	return EntityIsAlienStruct(pEdict);
}

bool EntityIsAlienStruct(const edict_t* pEdict)
{
	switch (pEdict->v.iuser3)
	{
	case AVH_USER3_HIVE:
	case AVH_USER3_DEFENSE_CHAMBER:
	case AVH_USER3_MOVEMENT_CHAMBER:
	case AVH_USER3_OFFENSE_CHAMBER:
	case AVH_USER3_SENSORY_CHAMBER:
	case AVH_USER3_ALIENRESTOWER:
	{
		return true;
	}
	default:
		break;
	}
	return false;
}

//
// IS ENEMY
//
// return true if pEntity is an enemy and can be damaged
// return false if not.
// STRATEGY'S VEHICLE SEATS (CHANGE 31). st_units seats a bot it ordered to board (st_vehicle_board): the vehicle hides it, makes it
// not solid and noclip, holds it at its seat and is its owner. Here it rides: no walk, no use key (the vehicle reads that as getting
// out), no jump; a gunner (the gunner's seat, or the tank's commander and his MG) picks the best enemy it sees from its seat
// (objplan::vehTargetScore: players, soldiers, the other side's vehicles and buildings; a player hidden in a vehicle is not, his
// vehicle is), looks at it and, once it has aimed at it for VEH_SETTLE, holds attack (and the tank gunner attack2 at infantry): the
// vehicle lays the turret where it looks and fires the seat's guns. A bot at the wheel (CHANGE 32) is driven by reTS's pilot and presses
// nothing of driving; the tank's driver is its gunner while the gunner's seat is empty. The view
// angles are written to pev->angles too, which RunPlayerMove hands the engine as the view.
namespace
{
	struct VehBot
	{
		int iTarget = 0;           // the edict it aims at, 0 none
		int iTargetKind = 0;
		float fAimedSince = 0.0f;
		float fNextLook = 0.0f;
		float fSeen = 0.0f;        // the clock of the last think, so a new map starts clean
		air::Track own, target;    // how fast its vehicle and its target move (CHANGE 43, 46)
		float fLaid = 0.0f;        // its gun points at the target since then, 0 it does not
		float fShell[2] = {};      // when it last pressed for a shell of each of its two guns (CHANGE 46, 47)
		float fFly[2] = {};        // and how long that one flies
	};

	VehBot g_VehBot[MAX_PLAYERS + 1];

	air::Vec AirVec(const Vector& v) { return { v.x, v.y, v.z }; }
	Vector AirBack(const air::Vec& v) { return Vector(v.x, v.y, v.z); }

	// Somebody or something of a side's own that a shot must not meet: its men, soldiers, vehicles and buildings.
	bool AirIsOwn(edict_t* pEnt, const int iSide)
	{
		if (pEnt == nullptr || pEnt->free || pEnt->v.takedamage == DAMAGE_NO || pEnt->v.team != iSide)
			return false;

		if ((pEnt->v.flags & (FL_CLIENT | FL_MONSTER)) != 0)
			return !(pEnt->v.effects & EF_NODRAW) && EntityIsAlive(pEnt);

		return StratIsVehicle(pEnt) ? pEnt->v.iuser3 == 0
			: std::strcmp(STRING(pEnt->v.classname), "st_building") == 0 || std::strcmp(STRING(pEnt->v.classname), "turret") == 0;
	}

	// The ammunition a vehicle has left for one of its weapons.
	float VehAmmo(const edict_t* pVeh, const int iWeapon)
	{
		return iWeapon == 0 ? pVeh->v.vuser1.x : (iWeapon == 1 ? pVeh->v.vuser1.y : (iWeapon == 2 ? pVeh->v.vuser1.z : pVeh->v.vuser2.x));
	}

	// The seat a bot has in its vehicle, from 1: seats 1 to 4 are published (euser1..4), the rest are passengers'.
	int VehSeatOf(const edict_t* pVeh, const edict_t* pBot)
	{
		const edict_t* seats[4] = { pVeh->v.euser1, pVeh->v.euser2, pVeh->v.euser3, pVeh->v.euser4 };

		for (int i = 0; i < 4; i++)
		{
			if (seats[i] == pBot)
				return i + 1;
		}

		return 5;
	}
}

// COVER (CHANGE 51)
//
// On Strategy's maps, for bots on foot. SUPPRESSING FIRE (rcbot_st_suppress): the enemy it fought is out of its sight; for 2.6 seconds it fires bursts at the
// place where it last saw him while others of its side are near, two of them at one place at the most, with nobody of its side in the line and with enough
// rounds kept. It walks on meanwhile; with a machine gun it kneels and stays. LOW COVER (rcbot_st_cover): with something low between it and an enemy
// farther than 350 it stays up to seven seconds, up to fire, down to load, when it is hit and in between. Its aim at what it sees is not changed.
// Cost: five looks a second, one trace each and only with an enemy in sight or lost a moment ago; the count of those near only when all else says yes.
namespace
{
	constexpr int COVER_SIDE_FIRES = 8;
	constexpr float COVER_TURN = 400.0f;          // degrees a second
	constexpr float COVER_SPREAD = 26.0f;         // units round the place, a burst

	struct CoverFire
	{
		float fUntil = 0.0f;
		Vector vPlace = Vector(0, 0, 0);
	};

	CoverFire g_CoverFires[objplan::SIDES_MOST + 1][COVER_SIDE_FIRES];
	int g_iCoverNext[objplan::SIDES_MOST + 1] = {};

	bool CoverHeavyGun(const int iType) { return iType == 32 || iType == 42 || iType == 58 || iType == 59; }   // the M60, the MG42, the Monsoon and the Mauler
}

// Whether rounds from the bot's gun get to a place, or to what stands right before it, and meet nobody of its side.
bool CBot::CoverClear(const Vector& vPlace) const
{
	TraceResult tr;

	UTIL_TraceLine(GetGunPosition(), vPlace, dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

	if (tr.pHit != nullptr && !FNullEnt(tr.pHit) && AirIsOwn(tr.pHit, pev->team))
		return false;

	return !tr.fStartSolid && (tr.flFraction >= 1.0f || (Vector(tr.vecEndPos) - vPlace).Length() < cover::NEAR_PLACE);
}

void CBot::CoverThink()
{
	const float fNow = gpGlobals->time;

	if (m_Cover.nextLook > fNow && m_Cover.nextLook < fNow + 1.0f)
		return;

	m_Cover.nextLook = fNow + cover::LOOK_EVERY;

	const bool bCover = CVAR_GET_FLOAT("rcbot_st_cover") > 0.0f, bFire = CVAR_GET_FLOAT("rcbot_st_suppress") > 0.0f;
	const int iSide = pev->team;

	if ((!bCover && !bFire) || !StratOn() || IsRoamer() || !IsAlive() || (pev->effects & EF_NODRAW) != 0 || pev->fuser4 != 0.0f || !objplan::isSide(iSide))
	{
		m_Cover.hold.stance = cover::NONE;
		m_Cover.fireTo = 0.0f;
		return;
	}

	if (m_Cover.seenAt > fNow || m_Cover.lastFire > fNow + cover::FIRE_FOR + 1.0f)
		m_Cover = cover::State();   // a new map's clock

	const bool bHit = pev->health < m_Cover.health;

	m_Cover.health = pev->health;

	edict_t* pEnemy = m_pEnemy;
	const bool bSeen = pEnemy != nullptr && !FNullEnt(pEnemy) && !pEnemy->free && HasCondition(BOT_CONDITION_SEE_ENEMY) && EntityIsAlive(pEnemy) &&
		((pEnemy->v.flags & FL_CLIENT) || EntityIsSoldier(pEnemy));

	if (bSeen)
	{
		const Vector vAt = EntityOrigin(pEnemy);

		m_Cover.seenAt = fNow;
		m_Cover.at[0] = vAt.x;
		m_Cover.at[1] = vAt.y;
		m_Cover.at[2] = vAt.z;
		m_Cover.target = ENTINDEX(pEnemy);
		m_Cover.serial = pEnemy->serialnumber;
		m_Cover.fireTo = 0.0f;
	}
	else if (m_Cover.target != 0)
	{
		// it fell in front of the bot, or it is long gone
		pEnemy = INDEXENT(m_Cover.target);

		if (fNow - m_Cover.seenAt > cover::LOST_MOST + cover::FIRE_FOR + 1.0f || pEnemy == nullptr || pEnemy->free ||
			pEnemy->serialnumber != m_Cover.serial || !EntityIsAlive(pEnemy))
		{
			m_Cover.target = 0;
			m_Cover.fireTo = 0.0f;
		}
	}

	if (m_Cover.target == 0)
	{
		if (m_Cover.hold.stance != cover::NONE)
			m_Cover.hold.end(fNow);

		return;
	}

	const hand::Read gun = HandRead();

	if (!gun.ok || !hand::isGun(gun.type))
	{
		m_Cover.hold.stance = cover::NONE;
		m_Cover.fireTo = 0.0f;
		return;
	}

	const Vector vPlace(m_Cover.at[0], m_Cover.at[1], m_Cover.at[2]);
	const float fDist = (vPlace - pev->origin).Length();
	const bool bRuns = (m_Tasks.HasSchedule(BOT_SCHED_RUN_FOR_COVER) && !gun.reloading) || m_Fight.runTo > fNow;

	if (bCover)
	{
		cover::Sees s;

		s.enemy = bSeen;
		s.dist = fDist;
		s.loading = gun.reloading;
		s.hit = bHit;
		s.runs = bRuns || pev->waterlevel > 1 || (pev->flags & FL_ONGROUND) == 0;

		// from a kneeling man's eye toward him: something that is nobody stands right before it
		if (bSeen && (m_Cover.hold.stance != cover::NONE || (fNow >= m_Cover.hold.rest && fDist >= cover::ENEMY_LEAST)))
		{
			TraceResult tr;
			const Vector vEye(pev->origin.x, pev->origin.y, pev->absmin.z + 31.0f);
			const Vector vWay = (vPlace - vEye).Normalize() * cover::COVER_NEAR;

			UTIL_TraceLine(vEye, vEye + vWay, dont_ignore_monsters, m_pEdict, &tr);
			s.low = tr.flFraction < 1.0f && (tr.pHit == nullptr || (tr.pHit->v.flags & (FL_CLIENT | FL_MONSTER)) == 0);
		}

		m_Cover.hold.step(s, fNow);
	}
	else
		m_Cover.hold.stance = cover::NONE;

	if (!bFire || bSeen || m_Cover.hold.stance == cover::DOWN || bRuns)
	{
		m_Cover.fireTo = 0.0f;
		return;
	}

	cover::Fire f;

	f.dist = fDist;
	f.lostFor = fNow - m_Cover.seenAt;
	f.sinceMine = fNow - m_Cover.lastFire;
	f.clip = gun.clip;
	f.reserve = gun.reserve;
	f.reloading = gun.reloading;

	if (m_Cover.fireTo > fNow)
	{
		f.clear = CoverClear(vPlace);

		if (!cover::goOn(f))
			m_Cover.fireTo = 0.0f;

		// each look another point round the place
		m_Cover.aim[0] = vPlace.x + RANDOM_FLOAT(-COVER_SPREAD, COVER_SPREAD);
		m_Cover.aim[1] = vPlace.y + RANDOM_FLOAT(-COVER_SPREAD, COVER_SPREAD);
		m_Cover.aim[2] = vPlace.z + RANDOM_FLOAT(-4.0f, COVER_SPREAD);
		return;
	}

	for (const CoverFire& c : g_CoverFires[iSide])
	{
		if (c.fUntil > fNow && c.fUntil < fNow + cover::FIRE_FOR + 1.0f && (c.vPlace - vPlace).Length() < 300.0f)
			f.others++;
	}

	if (!cover::mayStart(f) || (HazeSight() > 0.0f && fDist > HazeSight()) || SmokeBetween(GetGunPosition(), vPlace))
		return;

	// people of its side who have something of it
	for (int i = 1; i <= gpGlobals->maxClients && f.mates == 0; i++)
	{
		edict_t* pMate = INDEXENT(i);

		if (pMate == nullptr || pMate->free || pMate == m_pEdict || pMate->v.team != iSide || (pMate->v.effects & EF_NODRAW) != 0 || !EntityIsAlive(pMate))
			continue;

		if ((pMate->v.origin - pev->origin).Length() < cover::MATES_IN || (pMate->v.origin - vPlace).Length() < cover::MATES_IN)
			f.mates++;
	}

	if (f.mates == 0)
		return;

	f.clear = CoverClear(vPlace);

	if (!cover::start(f))
		return;

	m_Cover.fireFrom = fNow;
	m_Cover.fireTo = fNow + cover::FIRE_FOR;
	m_Cover.lastFire = m_Cover.fireTo;
	m_Cover.heavy = CoverHeavyGun(gun.type);
	m_Cover.aim[0] = vPlace.x;
	m_Cover.aim[1] = vPlace.y;
	m_Cover.aim[2] = vPlace.z;

	CoverFire& c = g_CoverFires[iSide][g_iCoverNext[iSide]];

	g_iCoverNext[iSide] = (g_iCoverNext[iSide] + 1) % COVER_SIDE_FIRES;
	c.fUntil = m_Cover.fireTo;
	c.vPlace = vPlace;
}

// FIGHTING (CHANGE 56), after RCBot v1.51b14 by [APG]RoboCop
//
// BURSTS (rcbot_bursts): from 768 units on, an automatic that kicks is fired in bursts of what its kick allows, then let settle. LIVE FRAGS
// (rcbot_dodge_grenades): five times a second a bot on foot asks the one list all share where the live ones will go off, and runs from one that is near
// and has nothing before it, behind something if one of five ways leads there; it keeps its aim meanwhile. Not in a Mech or a vehicle, not a citizen, not
// under the order to hold. HIT with nobody in sight, it looks there for half a second.
namespace
{
	struct LiveGrenades
	{
		float fNext = 0.0f;
		int n = 0;
		fight::Grenade g[fight::GRENADES_MOST];
	};

	LiveGrenades g_Live;

	// The live frags and where each will go off, worked out once for all bots, five times a second and only while somebody asks.
	const LiveGrenades& LiveNow()
	{
		const float fNow = gpGlobals->time;

		if (g_Live.fNext > fNow && g_Live.fNext < fNow + 1.0f)
			return g_Live;

		LiveGrenades now;
		edict_t* pGren = nullptr;

		now.fNext = fNow + fight::LOOK_EVERY;

		while (now.n < fight::GRENADES_MOST && (pGren = UTIL_FindEntityByClassname(pGren, "grenade")) != nullptr)
		{
			fight::Grenade& g = now.g[now.n++];
			const edict_t* pOwner = pGren->v.owner;

			g.index = ENTINDEX(pGren);
			g.serial = pGren->serialnumber;
			g.born = fNow;
			g.owner = FNullEnt(pOwner) ? 0 : ENTINDEX(const_cast<edict_t*>(pOwner));
			g.side = g.owner != 0 ? pOwner->v.team : 0;

			for (int i = 0; i < g_Live.n; i++)
			{
				if (g_Live.g[i].index == g.index && g_Live.g[i].serial == g.serial && g_Live.g[i].born <= fNow)
					g.born = g_Live.g[i].born;
			}

			frag::Vec vAt = { pGren->v.origin.x, pGren->v.origin.y, pGren->v.origin.z };
			const float fLeft = frag::FUSE - (fNow - g.born);

			if (fLeft > 0.0f && pGren->v.velocity.Length() > 50.0f)
			{
				const auto trace = [&](const frag::Vec& vA, const frag::Vec& vB)
				{
					TraceResult t;
					frag::Hit hit;

					UTIL_TraceLine(Vector(vA.x, vA.y, vA.z), Vector(vB.x, vB.y, vB.z), ignore_monsters, pGren, &t);
					hit.free = t.flFraction;
					hit.solid = t.fStartSolid != 0;
					hit.end = { t.vecEndPos.x, t.vecEndPos.y, t.vecEndPos.z };
					hit.normal = { t.vecPlaneNormal.x, t.vecPlaneNormal.y, t.vecPlaneNormal.z };
					return hit;
				};
				float fRest;

				vAt = frag::flight(vAt, { pGren->v.velocity.x, pGren->v.velocity.y, pGren->v.velocity.z }, std::max(CVAR_GET_FLOAT("sv_gravity"), 1.0f),
					std::min(std::max(gpGlobals->frametime, 0.005f), 0.05f), fRest, trace, fLeft);
			}

			g.at[0] = vAt.x;
			g.at[1] = vAt.y;
			g.at[2] = vAt.z + 8.0f;
		}

		g_Live = now;
		return g_Live;
	}
}

// Whether the trigger may be held at an enemy so far off, or the burst is over.
// On Strategy's maps, for a bot on foot (rcbot_st_aim): whether its view is on what it fights, so that a round fired now can meet it (CHANGE 62).
bool CBot::AimSettled(const float fDist)
{
	if (!StratAims() || m_pEnemy == nullptr)
		return true;

	Vector vWant = UTIL_VecToAngles(m_vStratAim - GetGunPosition());

	vWant.x = -vWant.x;   // the view's pitch is the other way round

	const float fHalf = m_bStratHead ? fight::HEAD_HALF : std::min(std::min(m_pEnemy->v.size.x, m_pEnemy->v.size.y) * 0.5f, 200.0f);
	const float fMost = fight::settleWithin(fHalf, fDist);

	return std::fabs(cover::turn(0.0f, vWant.y - pev->v_angle.y, 180.0f)) <= fMost && std::fabs(cover::turn(0.0f, vWant.x - pev->v_angle.x, 180.0f)) <= fMost * 1.5f;
}

bool CBot::StratAims() const
{
	return gBotGlobals.IsMod(MOD_TS) && StratOn() && !IsRoamer() && CVAR_GET_FLOAT("rcbot_st_aim") > 0.0f;
}

// Where the head (or the chest) of a man's model is in the pose he is in, whatever his box and his view_ofs say (a guard's are 47 units over his head,
// CHANGE 68). false: his model has no such part, or it lies outside his box (aim at the box then).
static bool BodyPart(const edict_t* pEnemy, const bool bHead, Vector& vAt)
{
	struct HitBox   // mstudiobbox_t of the model's file: the dlls' own studio.h has only its head
	{
		int bone, group;
		float low[3], high[3];
	};
	struct Parts
	{
		const void* of;
		short head, chest;
	};
	static Parts known[512];

	if ((pEnemy->v.flags & (FL_CLIENT | FL_MONSTER)) == 0 || pEnemy->v.modelindex <= 0 || pEnemy->v.modelindex >= 512)
		return false;

	const studiohdr_t* pHead = static_cast<const studiohdr_t*>(GET_MODEL_PTR(const_cast<edict_t*>(pEnemy)));

	if (pHead == nullptr)
		return false;

	Parts& part = known[pEnemy->v.modelindex];

	if (part.of != pHead)
	{
		const HitBox* pBox = reinterpret_cast<const HitBox*>(reinterpret_cast<const byte*>(pHead) + pHead->hitboxindex);

		part.of = pHead;
		part.head = part.chest = -1;
		for (int i = 0; i < pHead->numhitboxes; i++)
		{
			if (pBox[i].group == 1 && part.head < 0)
				part.head = static_cast<short>(pBox[i].bone);
			if (pBox[i].group == 2 && part.chest < 0)
				part.chest = static_cast<short>(pBox[i].bone);
		}

		// a model whose boxes have no groups (the neutral defenders' soldier has 30, all of group 0): by its bones' names (CHANGE 68)
		if (part.head < 0 || part.chest < 0)
		{
			constexpr int BONE_BYTES = 112;   // mstudiobone_t of the model's file; its name comes first, 32 characters
			const char* const pBones = reinterpret_cast<const char*>(pHead) + pHead->boneindex;
			const bool bHead0 = part.head < 0, bChest0 = part.chest < 0;
			float fMost = 0.0f;

			for (int i = 0; i < pHead->numhitboxes; i++)
			{
				if (pBox[i].bone < 0 || pBox[i].bone >= pHead->numbones)
					continue;

				const char* const szBone = pBones + BONE_BYTES * pBox[i].bone;
				const float fBulk = (pBox[i].high[0] - pBox[i].low[0]) * (pBox[i].high[1] - pBox[i].low[1]) * (pBox[i].high[2] - pBox[i].low[2]);

				if (bHead0 && part.head < 0 && std::strstr(szBone, "Head") != nullptr)
					part.head = static_cast<short>(pBox[i].bone);
				if (bChest0 && std::strstr(szBone, "Spine") != nullptr && fBulk > fMost)
				{
					part.chest = static_cast<short>(pBox[i].bone);
					fMost = fBulk;
				}
			}
		}
	}

	const short iBone = bHead ? part.head : part.chest;

	if (iBone < 0 || iBone >= pHead->numbones)
		return false;

	Vector vBone = vAt, vTurn;

	GET_BONE_POSITION(pEnemy, iBone, vBone, vTurn);

	const Vector vMid = pEnemy->v.absmin + pEnemy->v.size / 2;

	if (std::fabs(vBone.x - vMid.x) > 40.0f || std::fabs(vBone.y - vMid.y) > 40.0f || std::fabs(vBone.z - vMid.z) > pEnemy->v.size.z * 0.5f + 8.0f)
		return false;

	vAt = vBone;
	return true;
}

// DELIBERATE FIRE (CHANGE 63)
//
// Where it aims at a man on Strategy's maps: at his chest, or at his head where that is all that shows of him, ahead by his way less its own (its view
// is that much behind), beside it by its hand's error (rcbot_st_aim_error degrees), which gets less the longer it sees him.
Vector CBot::StratAimAt(const edict_t* pEnemy, const float fLead)
{
	const float fNow = gpGlobals->time;

	m_bStratHead = !HasCondition(BOT_CONDITION_SEE_ENEMY_BODY) && HasCondition(BOT_CONDITION_SEE_ENEMY_HEAD);

	if (m_fStratErr <= fNow || m_fStratErr > fNow + 2.0f)
	{
		m_fStratErr = fNow + RANDOM_FLOAT(0.5f, 1.1f);
		m_vStratErr = Vector(RANDOM_FLOAT(-1.0f, 1.0f), RANDOM_FLOAT(-1.0f, 1.0f), RANDOM_FLOAT(-1.0f, 1.0f));
	}

	Vector vAt;

	// the chest, or the head when sandbags stand before the chest: what it sees of him is a guess by his box, a line to the part itself is not
	for (int i = m_bStratHead ? 1 : 0; i < 2; i++)
	{
		TraceResult tr;

		m_bStratHead = i == 1;
		if (!BodyPart(pEnemy, m_bStratHead, vAt))
		{
			vAt = m_bStratHead ? pEnemy->v.origin + pEnemy->v.view_ofs : EntityOrigin(pEnemy);
			if (!m_bStratHead)
				vAt.z += pEnemy->v.size.z * fight::CHEST;
			else   // a guard's view_ofs is far over his head (CHANGE 68)
				vAt.z = std::min(vAt.z, pEnemy->v.absmax.z - 6.0f);
		}

		UTIL_TraceLine(GetGunPosition(), vAt, dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);
		m_bStratOpen = tr.flFraction >= 1.0f || tr.pHit == pEnemy;
		if (m_bStratOpen)
			break;
	}

	const float fDist = (vAt - GetGunPosition()).Length();
	const float fError = std::min(std::max(CVAR_GET_FLOAT("rcbot_st_aim_error"), 0.0f), 10.0f) * 0.0174533f * fDist *
		fight::steadies(std::max(fNow - m_fFirstSeeEnemyTime, 0.0f)) * haze::blur(HazeSight(), fDist);

	return vAt + m_vStratErr * fError + (pEnemy->v.velocity - pev->velocity) * fLead;
}

// Whether a round along its view gets as far as its enemy and meets none of its own on the way.
bool CBot::FireLine(const edict_t* pEnemy, const float fDist) const
{
	TraceResult tr;
	const Vector vGun = GetGunPosition();

	UTIL_MakeVectors(pev->v_angle);
	UTIL_TraceLine(vGun, vGun + gpGlobals->v_forward * (fDist + 64.0f), dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

	edict_t* pHit = tr.pHit;

	if (tr.flFraction >= 1.0f || pHit == pEnemy)
		return true;

	if (pHit != nullptr && !FNullEnt(pHit))
	{
		if (AirIsOwn(pHit, pev->team))
			return false;
		if ((pHit->v.flags & (FL_CLIENT | FL_MONSTER)) != 0)
			return true;                 // another of theirs stands before him
	}

	// at a building or a vehicle: its box is wide, the middle of it is no measure. Somebody in an open seat or at a tower's gun has a place (CHANGE 61)
	if ((pEnemy->v.flags & (FL_CLIENT | FL_MONSTER)) == 0)
	{
		Vector vAt;

		return StratGunnerAt(const_cast<edict_t*>(pEnemy), vGun, m_pEdict, vAt) &&
			(Vector(tr.vecEndPos) - vGun).Length() >= (vAt - vGun).Length() - fight::SHORT_OF;
	}

	return (Vector(tr.vecEndPos) - vGun).Length() >= fDist - fight::SHORT_OF;
}

// Right before its command goes to the engine: with a gun in its hands and a man in its sights it stands to fire (rcbot_st_halt), and it lets the
// trigger go where the round would end in something else, the man is farther off than the gun fights, or there is nobody. Suppressing fire (CHANGE 51)
// and the launcher have their own rules.
void CBot::FireMove()
{
	const float fNow = gpGlobals->time;
	const bool bHit = pev->health < m_Fight.halted;

	m_Fight.halted = pev->health;

	if (!StratAims() || !IsAlive() || (pev->effects & EF_NODRAW) != 0 || pev->fuser4 != 0.0f)
		return;

	edict_t* pEnemy = m_pEnemy;

	if (pEnemy != nullptr && (FNullEnt(pEnemy) || pEnemy->free))
		pEnemy = nullptr;

	if (pEnemy == nullptr && (pev->button & IN_ATTACK) == 0)
		return;

	const hand::Read gun = HandRead();

	if (!gun.ok || !hand::isGun(gun.type))
		return;

	const bool bSuppress = m_Cover.fireTo > fNow && m_Cover.fireTo < fNow + cover::FIRE_FOR + 1.0f;

	if (pEnemy == nullptr)
	{
		if (!bSuppress)
			pev->button &= ~IN_ATTACK;
		return;
	}

	const bool bMan = (pEnemy->v.flags & (FL_CLIENT | FL_MONSTER)) != 0;
	const float fDist = DistanceFromEdict(pEnemy);
	const bool bInReach = fDist <= fight::reachOf(gun.type) * fight::REACH_MORE;

	if (bMan && CVAR_GET_FLOAT("rcbot_st_halt") > 0.0f)
	{
		const bool bWant = fDist >= fight::HALT_FROM && bInReach && !gun.reloading && gun.clip > 0 && HasCondition(BOT_CONDITION_SEE_ENEMY) &&
			EntityIsAlive(pEnemy) && m_bStratOpen && m_Fight.runTo <= fNow && pev->waterlevel < 2 && (pev->flags & FL_ONGROUND) != 0;

		if (m_Fight.halt.step(bWant, bHit, fNow))
		{
			m_fMoveSpeed = 0.0f;
			m_fStrafeSpeed = 0.0f;
			pev->button &= ~(IN_JUMP | IN_ALT1 | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT);
		}
	}

	if ((pev->button & IN_ATTACK) == 0 || bSuppress || pEnemy == m_pBlockingDoor)
		return;

	if (((bMan || StratIsVehicle(pEnemy)) && !bInReach) || (bMan && !EntityIsAlive(pEnemy)) || !FireLine(pEnemy, fDist))
		pev->button &= ~IN_ATTACK;
}

// ROOM BETWEEN THEM (CHANGE 65)
//
// The bots who follow one player, in a fight: closer than fight::APART to another of them, or to him, a bot steps straight away from him, its view
// and its trigger as they are. Not from behind its cover, not off an edge, not into a wall.
void CBot::ApartMove()
{
	const float fNow = gpGlobals->time;
	fight::Apart& s = m_Fight.apart;

	if (m_pEnemy == nullptr || !StratOn() || CVAR_GET_FLOAT("rcbot_st_apart") <= 0.0f || !IsAlive() || (pev->effects & EF_NODRAW) != 0 ||
		pev->fuser4 != 0.0f || (pev->flags & FL_ONGROUND) == 0 || pev->waterlevel > 1 || IsOnLadder() || m_Cover.hold.stance != cover::NONE ||
		(m_Fight.runTo > fNow && m_Fight.runTo < fNow + 1.0f))
	{
		s.goes = false;
		return;
	}

	if (fNow >= s.next || s.next > fNow + 1.0f)
	{
		s.next = fNow + 0.2f;

		const objplan::Order* pCmd = CmdOf(ENTINDEX(m_pEdict));

		if (pCmd == nullptr || !objplan::orderHasSpot(*pCmd))
		{
			s.goes = false;
			return;
		}

		float at[MAX_PLAYERS][2];
		int n = 0;

		for (int i = 1; i <= gpGlobals->maxClients && n < MAX_PLAYERS; i++)
		{
			const edict_t* p = INDEXENT(i);

			if (p == nullptr || p == m_pEdict || p->free || (p->v.flags & FL_CLIENT) == 0 || p->v.deadflag != DEAD_NO || p->v.team != pev->team ||
				(p->v.effects & EF_NODRAW) != 0 || std::fabs(p->v.origin.z - pev->origin.z) > 72.0f)
				continue;

			if (i != pCmd->target)
			{
				const objplan::Order* pHis = CmdOf(i);

				if (pHis == nullptr || pHis->kind != objplan::O_FOLLOW || pHis->target != pCmd->target)
					continue;
			}

			at[n][0] = p->v.origin.x;
			at[n][1] = p->v.origin.y;
			n++;
		}

		if (s.step(at, n, pev->origin.x, pev->origin.y, ENTINDEX(m_pEdict)))
		{
			const float fAway = s.yaw;

			s.goes = false;

			for (const float fWay : fight::WAYS)
			{
				const float fYaw = (fAway + fWay) * frag::RAD;
				const Vector vEnd = pev->origin + Vector(std::cos(fYaw), std::sin(fYaw), 0.0f) * fight::APART_STEP;
				TraceResult tr;

				TRACE_HULL(pev->origin, vEnd, dont_ignore_monsters, (pev->flags & FL_DUCKING) ? head_hull : human_hull, m_pEdict, &tr);
				if (tr.flFraction < 1.0f || tr.fStartSolid)
					continue;

				UTIL_TraceLine(vEnd, vEnd - Vector(0.0f, 0.0f, 100.0f), ignore_monsters, m_pEdict, &tr);
				if (tr.flFraction >= 1.0f)
					continue;

				s.yaw = fAway + fWay;
				s.goes = true;
				break;
			}
		}
	}

	if (!s.goes)
		return;

	const float fTurn = (s.yaw - pev->angles.y) * frag::RAD, fSpeed = std::max(m_fMaxSpeed, 1.0f);

	m_fMoveSpeed = std::cos(fTurn) * fSpeed;
	m_fStrafeSpeed = -std::sin(fTurn) * fSpeed;
	pev->button &= ~(IN_JUMP | IN_ALT1 | IN_DUCK | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT);
}

// rcbot_st_follow_log seconds: what a follower who is more than 1200 units from his player does, in the server's log, and one his leader sent
// somewhere (it followed a player within the last minute) while it is not there.
void CBot::FollowLog()
{
	static float s_fNext[MAX_PLAYERS + 1];
	const float fEvery = CVAR_GET_FLOAT("rcbot_st_follow_log"), fNow = gpGlobals->time;
	const int iIndex = ENTINDEX(m_pEdict);

	if (fEvery <= 0.0f || iIndex < 1 || iIndex > MAX_PLAYERS || (fNow < s_fNext[iIndex] && s_fNext[iIndex] < fNow + fEvery + 1.0f) || !StratOn())
		return;

	s_fNext[iIndex] = fNow + fEvery;

	const objplan::Order* pCmd = CmdOf(iIndex);
	const edict_t* pLeader = pCmd != nullptr && pCmd->kind == objplan::O_FOLLOW ? ObjPlayerEdict(pCmd->target) : nullptr;

	const ObjBot& st = g_ObjBot[iIndex];

	if (pCmd == nullptr || !IsAlive() || (pLeader != nullptr ? (pLeader->v.origin - pev->origin).Length2D() < 1200.0f :
		fNow < st.fFollowed || fNow > st.fFollowed + 60.0f || (Vector(pCmd->x, pCmd->y, pCmd->z) - pev->origin).Length2D() < 150.0f))
		return;

	const CBotTask* pTask = m_Tasks.CurrentTask();
	const bool bEnemy = m_pEnemy != nullptr && !FNullEnt(m_pEnemy);
	const float fGone = st.bWalking ? (pev->origin - st.vProgressFrom).Length() : -1.0f;
	char szUnder[64] = "none";   // the kinds of task it has queued besides the one it is at
	std::size_t nUnder = 0;

	for (int i = 1; i < 100 && nUnder + 6 < sizeof szUnder; i++)
	{
		if ((pTask == nullptr || i != static_cast<int>(pTask->Task())) && m_Tasks.HasTask(static_cast<eBotTask>(i)))
			nUnder += snprintf(szUnder + nUnder, sizeof szUnder - nUnder, nUnder != 0 ? "+%d" : "%d", i);
	}

	UTIL_LogPrintf("[RCBOT FOLLOW] %d: order %d, %.0f from player %d, at %.0f %.0f %.0f, place %.0f; task %d, schedule %d, post %d; enemy %s at %.0f, seen %d; path's goal %d (%.0f from the place, task's %d), next waypoint %d; under it %s; led away %.0f, drops %d, straight %d, cut %d and %d; asks %d, off %d, nowhere %d, walked %.0f in %.1f s; speed %.0f, wants %.0f; seated %d\n",
		iIndex, pCmd->kind, pLeader != nullptr ? (pLeader->v.origin - pev->origin).Length2D() : -1.0f, pCmd->target, pev->origin.x, pev->origin.y,
		pev->origin.z, (Vector(pCmd->x, pCmd->y, pCmd->z) - pev->origin).Length2D(),
		pTask != nullptr ? static_cast<int>(pTask->Task()) : -1, pTask != nullptr ? pTask->GetScheduleId() : -1, st.bRunning && st.bCmd,
		bEnemy ? STRING(m_pEnemy->v.classname) : "none", bEnemy ? (m_pEnemy->v.origin - pev->origin).Length() : 0.0f, HasCondition(BOT_CONDITION_SEE_ENEMY),
		m_iWaypointGoalIndex, m_iWaypointGoalIndex >= 0 ? (WaypointOrigin(m_iWaypointGoalIndex) - Vector(pCmd->x, pCmd->y, pCmd->z)).Length2D() : -1.0f,
		pTask != nullptr && pTask->Task() == BOT_TASK_FIND_PATH ? pTask->TaskInt() : -1, m_iCurrentWaypointIndex, szUnder, st.Away.gone, st.Away.drops,
		st.Away.straight, st.nCutStock, st.nCutAway, st.nAsks, st.bOff, st.bNowhere,
		fGone, st.bWalking ? fNow - st.fProgressTime : 0.0f, pev->velocity.Length2D(), std::sqrt(m_fMoveSpeed * m_fMoveSpeed + m_fStrafeSpeed * m_fStrafeSpeed),
		(pev->effects & EF_NODRAW) != 0);
}

// THE INFANTRY'S MOVEMENT (CHANGE 66)
//
// With st_move 1 a Strategy map has its own: no stunt, a sprint, lying down (mp.dll, h9_soldier.cpp). The last word before the command goes: whatever
// pressed TS's stunt key (the perceptron, a sighting, a squad) is let go of, and bot_march.h says when it sprints, crouches or lies down.
void CBot::MarchMove()
{
	if (!StratOn() || IsRoamer() || CVAR_GET_FLOAT("st_move") <= 0.0f)
		return;

	pev->button &= ~(IN_ALT1 | march::KEY);

	if (!IsAlive() || (pev->effects & EF_NODRAW) != 0 || pev->fuser4 != 0.0f)
		return;

	const float fNow = gpGlobals->time;
	const bool bLies = (pev->iuser4 & march::LYING) == march::LYING;

	if (CVAR_GET_FLOAT("rcbot_st_march") <= 0.0f)
	{
		if (bLies && (pev->button & IN_JUMP) == 0)
			pev->button |= IN_JUMP;
		return;
	}

	edict_t* pEnemy = m_pEnemy;

	if (pEnemy != nullptr && (FNullEnt(pEnemy) || pEnemy->free))
		pEnemy = nullptr;

	const bool bSeen = pEnemy != nullptr && HasCondition(BOT_CONDITION_SEE_ENEMY) && EntityIsAlive(pEnemy);
	const float fFeet = pev->absmin.z + 1.0f;
	march::Now n = {};

	n.time = fNow;
	n.seen = bSeen;
	n.hit = pev->health < m_March.health;
	m_March.health = pev->health;
	n.ground = (pev->flags & FL_ONGROUND) != 0 && pev->waterlevel < 2 && !IsOnLadder();
	n.forward = m_fMoveSpeed;
	n.side = m_fStrafeSpeed;
	n.full = std::max(m_fMaxSpeed, 1.0f);
	n.to = -1.0f;
	n.spent = pev->fuser2;
	n.halted = m_Fight.halt.until > fNow && m_fMoveSpeed == 0.0f && m_fStrafeSpeed == 0.0f;
	n.dist = pEnemy != nullptr ? DistanceFromEdict(pEnemy) : 0.0f;
	n.lies = bLies;
	n.at[0] = pev->origin.x;
	n.at[1] = pev->origin.y;

	if (bSeen && (n.halted || bLies) && (m_March.nextLook <= fNow || m_March.nextLook > fNow + 1.0f))
	{
		m_March.nextLook = fNow + march::LOOK_EVERY;

		const Vector vFeet(pev->origin.x, pev->origin.y, fFeet);
		const Vector vEnd = m_bStratOpen ? m_vStratAim : EntityOrigin(pEnemy);
		const auto open = [&](const float fUp)
		{
			TraceResult tr;

			UTIL_TraceLine(vFeet + Vector(0.0f, 0.0f, fUp), vEnd, dont_ignore_monsters, dont_ignore_glass, m_pEdict, &tr);
			return tr.flFraction >= 0.98f || tr.pHit == pEnemy;
		};

		m_March.openLow = open(30.0f);    // the eyes of one who crouches and of one who lies, over his feet
		m_March.openLying = open(18.0f);
		m_March.room = false;

		if (!bLies && m_March.posted(fNow) && m_March.openLying)
		{
			// a doorway or a passage: walls at both sides; or one of its own close by
			const float fYaw = pev->v_angle.y * frag::RAD;
			const Vector vSide(-std::sin(fYaw) * 64.0f, std::cos(fYaw) * 64.0f, 0.0f), vMid = vFeet + Vector(0.0f, 0.0f, 24.0f);
			TraceResult a, b;

			UTIL_TraceLine(vMid, vMid + vSide, ignore_monsters, m_pEdict, &a);
			UTIL_TraceLine(vMid, vMid - vSide, ignore_monsters, m_pEdict, &b);
			m_March.room = a.flFraction >= 1.0f || b.flFraction >= 1.0f;

			for (int i = 1; i <= gpGlobals->maxClients && m_March.room; i++)
			{
				const edict_t* p = INDEXENT(i);

				if (p != nullptr && p != m_pEdict && !p->free && (p->v.flags & FL_CLIENT) && p->v.deadflag == DEAD_NO && p->v.team == pev->team &&
					(p->v.origin - pev->origin).Length() < 80.0f)
					m_March.room = false;
			}
		}
	}

	n.openLow = m_March.openLow;
	n.openLying = m_March.openLying;
	n.room = m_March.room;

	const march::Do d = march::step(m_March, n);

	if (bLies)
	{
		// jump and crouch are what gets it up: only when it means to
		pev->button &= ~(IN_JUMP | IN_DUCK);
		if (d.up)
			pev->button |= IN_JUMP;
		return;
	}

	if (d.sprint)
		pev->button |= march::KEY;
	if (d.crouch)
		pev->button |= IN_DUCK;
	if (d.down)
		pev->button |= IN_ALT1;
}

// DETOURS (CHANGE 63)
//
// The waypoints were laid on the empty map: a building that goes up between two of them, or before the place an order leads to, stands in the walk, and
// a bot ran against it until the order lapsed. On its straight way to vTo it goes round the boxes of the buildings and the parked vehicles near it
// (g_vUnderLow, anew every 5 s) by the shortest way round their corners, a corner the ground shuts left out. And past one of its own whom it walks
// into it goes on his right. rcbot_st_detour 0: straight, as before.
Vector CBot::Detour(const Vector& vTo)
{
	const float fNow = gpGlobals->time;

	if (!gBotGlobals.IsMod(MOD_TS) || !StratOn() || IsRoamer() || !IsAlive() || CVAR_GET_FLOAT("rcbot_st_detour") <= 0.0f)
		return vTo;

	detour::State& s = m_Detour;

	if (s.until > fNow + 1.0f || s.sideTo > fNow + 2.0f || s.slowSince > fNow)
		s = detour::State();   // a new map's clock

	Vector vGo = vTo;

	if (s.until > fNow && std::fabs(s.aim[0] - vTo.x) < 64.0f && std::fabs(s.aim[1] - vTo.y) < 64.0f)
	{
		if (s.round)
			vGo = Vector(s.to[0], s.to[1], vTo.z);
	}
	else
	{
		// the boxes near it, the nearest ones where there are many
		detour::Box b[detour::BOXES_MOST];
		float fFar[detour::BOXES_MOST];
		int n = 0;
		const float fFeet = pev->absmin.z;

		for (int i = 0; i < g_nUnderBoxes; i++)
		{
			const Vector& l = g_vUnderLow[i];
			const Vector& h = g_vUnderHigh[i];
			const float fX = std::max(std::max(l.x - pev->origin.x, pev->origin.x - h.x), 0.0f);
			const float fY = std::max(std::max(l.y - pev->origin.y, pev->origin.y - h.y), 0.0f);
			const float f = fX * fX + fY * fY;
			detour::Box q;

			q.lo[0] = l.x; q.lo[1] = l.y; q.lo[2] = l.z;
			q.hi[0] = h.x; q.hi[1] = h.y; q.hi[2] = h.z;

			if (f > detour::LOOK * detour::LOOK || !detour::stands(q, fFeet))
				continue;

			int k = n;

			if (n == detour::BOXES_MOST)
			{
				k = 0;
				for (int j = 1; j < n; j++)
					k = fFar[j] > fFar[k] ? j : k;
				if (fFar[k] <= f)
					continue;
			}
			else
				n++;

			b[k] = q;
			fFar[k] = f;
		}

		// no farther ahead than the boxes were asked for
		const Vector vWay = Vector(vTo.x - pev->origin.x, vTo.y - pev->origin.y, 0.0f);
		const float fWay = vWay.Length();
		const float fCut = fWay > detour::LOOK ? detour::LOOK / fWay : 1.0f;
		const detour::Spot from = { pev->origin.x, pev->origin.y };
		const detour::Spot to = { from.x + vWay.x * fCut, from.y + vWay.y * fCut };
		detour::Spot out = to;
		int iShut[6], nShut = 0, iCorner = -1;

		// the corners it could not get past a moment ago (CHANGE 64)
		for (int i = 0; i < n * 4 && nShut < 5; i++)
		{
			if (detour::isShut(s, detour::corner(b[i / 4], i % 4), fNow))
				iShut[nShut++] = i;
		}

		while (n > 0 && detour::way(b, n, from, to, iShut, nShut, out, iCorner) && iCorner >= 0 && nShut < 6)
		{
			TraceResult tr;
			const Vector vUp = pev->origin + Vector(0.0f, 0.0f, 20.0f);

			TRACE_HULL(vUp, Vector(out.x, out.y, vUp.z), true, human_hull, m_pEdict, &tr);

			if (tr.flFraction >= 1.0f || tr.fStartSolid || tr.vecPlaneNormal.z > 0.6f)
				break;

			iShut[nShut++] = iCorner;
			iCorner = -1;
		}

		s.round = iCorner >= 0;
		s.to[0] = out.x;
		s.to[1] = out.y;
		s.aim[0] = vTo.x;
		s.aim[1] = vTo.y;
		s.until = fNow + detour::EVERY * RANDOM_FLOAT(0.8f, 1.2f);

		if (s.round)
			vGo = Vector(out.x, out.y, vTo.z);
	}

	// held up by one of its own
	if (s.sideTo <= fNow)
	{
		if (pev->velocity.Length2D() > 60.0f || (pev->flags & FL_ONGROUND) == 0)
			s.slowSince = 0.0f;
		else if (s.slowSince <= 0.0f)
			s.slowSince = fNow;
		else if (fNow - s.slowSince > detour::HELD)
		{
			const Vector vDir = Vector(vGo.x - pev->origin.x, vGo.y - pev->origin.y, 0.0f).Normalize();

			s.slowSince = 0.0f;

			for (int i = 1; i <= gpGlobals->maxClients; i++)
			{
				const edict_t* pMate = INDEXENT(i);

				if (pMate == nullptr || pMate->free || pMate == m_pEdict || (pMate->v.effects & EF_NODRAW) != 0 || pMate->v.deadflag != DEAD_NO)
					continue;

				const Vector vHim = Vector(pMate->v.origin.x - pev->origin.x, pMate->v.origin.y - pev->origin.y, 0.0f);

				if (vHim.Length() < 60.0f && std::fabs(pMate->v.origin.z - pev->origin.z) < 72.0f && DotProduct(vHim, vDir) > 8.0f)
				{
					s.sideTo = fNow + detour::PAST;
					break;
				}
			}
		}
	}

	if (s.sideTo > fNow)
	{
		const Vector vDir = Vector(vGo.x - pev->origin.x, vGo.y - pev->origin.y, 0.0f).Normalize();
		const float fRad = -detour::PAST_BY * 0.0174533f;

		vGo = Vector(pev->origin.x + (vDir.x * std::cos(fRad) - vDir.y * std::sin(fRad)) * 100.0f,
			pev->origin.y + (vDir.x * std::sin(fRad) + vDir.y * std::cos(fRad)) * 100.0f, vGo.z);
	}

	return vGo;
}

// It does not get on (CHANGE 64): 0 at none of the boxes it walks round, 1 at one, which no jump helps against, 2 at one on its way round a corner:
// that corner is shut for a while, and it goes the other way.
int CBot::DetourStuck()
{
	const float fNow = gpGlobals->time;

	if (!gBotGlobals.IsMod(MOD_TS) || !StratOn() || IsRoamer() || !IsAlive() || CVAR_GET_FLOAT("rcbot_st_detour") <= 0.0f)
		return 0;

	const detour::Spot me = { pev->origin.x, pev->origin.y };
	bool bAt = false;

	for (int i = 0; i < g_nUnderBoxes && !bAt; i++)
	{
		detour::Box q;

		for (int k = 0; k < 3; k++)
		{
			q.lo[k] = g_vUnderLow[i][k];
			q.hi[k] = g_vUnderHigh[i][k];
		}
		bAt = q.hi[2] > pev->absmin.z + detour::JUMPED && q.lo[2] < pev->absmin.z + detour::TALL && detour::within(q, me, detour::AT);
	}

	if (!bAt)
		return 0;
	if (!m_Detour.round || m_Detour.until <= fNow - 1.0f)
		return 1;

	detour::shut(m_Detour, { m_Detour.to[0], m_Detour.to[1] }, fNow);
	return 2;
}

bool CBot::BurstHold(const float fDist)
{
	if (fDist <= fight::BURST_FROM || pev->fuser4 != 0.0f || CVAR_GET_FLOAT("rcbot_bursts") <= 0.0f)
		return true;

	const hand::Read gun = HandRead();

	return !gun.ok || gun.reloading || m_Fight.burst.hold(gun.type, gun.clip, fDist, gpGlobals->time);
}

void CBot::FightThink()
{
	const float fNow = gpGlobals->time;
	const bool bHit = pev->health < m_Fight.health;

	m_Fight.health = pev->health;

	if (!IsAlive() || (pev->effects & EF_NODRAW) != 0 || IsRoamer())
	{
		m_Fight.runTo = m_Fight.turnTo = 0.0f;
		return;
	}

	if (m_Fight.turnTo > fNow + fight::TURN_FOR || m_Fight.nextLook > fNow + 1.0f)
		m_Fight = fight::State();   // a new map's clock

	if (bHit && m_pEnemy == nullptr && !IsOnLadder())
	{
		const edict_t* pFrom = pev->dmg_inflictor;

		if (pFrom != nullptr && !FNullEnt(pFrom) && !pFrom->free && pFrom != m_pEdict)
		{
			const Vector vFrom = EntityOrigin(const_cast<edict_t*>(pFrom));

			if ((vFrom - pev->origin).Length() > 64.0f)
			{
				m_Fight.from[0] = vFrom.x;
				m_Fight.from[1] = vFrom.y;
				m_Fight.from[2] = vFrom.z;
				m_Fight.turnTo = fNow + fight::TURN_FOR;
			}
		}
	}

	if (fNow < m_Fight.nextLook)
		return;

	m_Fight.nextLook = fNow + fight::LOOK_EVERY;
	DodgeThink();
}

// A live frag near: which way to run (DodgeMove runs it).
void CBot::DodgeThink()
{
	const float fNow = gpGlobals->time;

	m_Fight.runTo = 0.0f;

	if (pev->fuser4 != 0.0f || pev->waterlevel > 1 || IsOnLadder() || CVAR_GET_FLOAT("rcbot_dodge_grenades") <= 0.0f)
		return;

	const LiveGrenades& live = LiveNow();
	const fight::Grenade* pNear = nullptr;
	float fNear = 0.0f;

	for (int i = 0; i < live.n; i++)
	{
		const fight::Grenade& g = live.g[i];
		const float fDist = (Vector(g.at[0], g.at[1], g.at[2]) - pev->origin).Length();

		if (fDist >= fight::DANGER || (pNear != nullptr && fDist >= fNear))
			continue;

		// a team-mate's that cannot hurt it; its own while it runs from it already (FragThink)
		if (g.owner != ENTINDEX(m_pEdict) ? g.side > 0 && g.side == pev->team && !MechNow().bFriendlyFire :
			fNow - m_Frag.lastThrow < frag::FUSE && m_Tasks.HasSchedule(BOT_SCHED_RUN_FOR_COVER))
			continue;

		pNear = &g;
		fNear = fDist;
	}

	if (pNear == nullptr)
		return;

	const objplan::Order* pCmd = StratOn() ? CmdOf(ENTINDEX(m_pEdict)) : nullptr;

	if (pCmd != nullptr && pCmd->kind == objplan::O_HOLD)
		return;

	const Vector vBlast(pNear->at[0], pNear->at[1], pNear->at[2]);
	TraceResult tr;

	UTIL_TraceLine(vBlast, pev->origin, ignore_monsters, m_pEdict, &tr);

	if (!fight::flee(fNear, frag::FUSE - (fNow - pNear->born), tr.flFraction >= 0.98f))
		return;

	Vector vAway = pev->origin - vBlast;

	vAway.z = 0.0f;

	const float fAway = vAway.Length() < 16.0f ? pev->angles.y + 180.0f : UTIL_VecToAngles(vAway).y;
	float fBest = 0.0f;

	for (const float fWay : fight::WAYS)
	{
		const float fYaw = (fAway + fWay) * frag::RAD;
		const Vector vDir(std::cos(fYaw), std::sin(fYaw), 0.0f);

		TRACE_HULL(pev->origin, pev->origin + vDir * fight::RUN, true, (pev->flags & FL_DUCKING) ? head_hull : human_hull, m_pEdict, &tr);

		const Vector vEnd = tr.vecEndPos;
		const float fFree = (vEnd - pev->origin).Length();

		UTIL_TraceLine(vEnd, vEnd - Vector(0.0f, 0.0f, 160.0f), ignore_monsters, m_pEdict, &tr);

		const bool bGround = tr.flFraction < 1.0f;

		UTIL_TraceLine(vBlast, vEnd, ignore_monsters, m_pEdict, &tr);

		const float fWorth = fight::worth(fFree, (vEnd - vBlast).Length(), bGround, tr.flFraction < 0.98f);

		if (fWorth > fBest)
		{
			fBest = fWorth;
			m_Fight.yaw = fAway + fWay;
			m_Fight.runTo = fNow + fight::LOOK_EVERY * 1.5f;
		}

		if (fBest > 1000.0f)
			break;   // behind something: good enough
	}
}

// Right before the bot's command goes to the engine: away from the frag, whatever its task says, its view as it is.
void CBot::DodgeMove()
{
	if (m_Fight.runTo <= gpGlobals->time || m_Fight.runTo > gpGlobals->time + 1.0f || !IsAlive() || (pev->effects & EF_NODRAW) != 0)
		return;

	const float fTurn = (m_Fight.yaw - pev->angles.y) * frag::RAD, fSpeed = std::max(m_fMaxSpeed, 1.0f);

	m_fMoveSpeed = std::cos(fTurn) * fSpeed;
	m_fStrafeSpeed = -std::sin(fTurn) * fSpeed;
	pev->button &= ~(IN_DUCK | IN_USE | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT);
}

// Right before the bot's command goes to the engine: the keys and the view of what CoverThink said.
void CBot::CoverMove()
{
	const float fNow = gpGlobals->time;
	const cover::Stance stance = m_Cover.hold.stance;
	const bool bFires = m_Cover.fireTo > fNow && m_Cover.fireTo < fNow + cover::FIRE_FOR + 1.0f;

	if ((stance == cover::NONE && !bFires) || !IsAlive() || (pev->effects & EF_NODRAW) != 0)
	{
		m_Cover.ownView = false;
		return;
	}

	if (stance != cover::NONE || (bFires && m_Cover.heavy))
	{
		m_fMoveSpeed = 0.0f;
		m_fStrafeSpeed = 0.0f;
		pev->button &= ~(IN_JUMP | IN_ALT1 | IN_FORWARD | IN_BACK | IN_MOVELEFT | IN_MOVERIGHT | IN_DUCK);

		if (stance == cover::DOWN || (stance == cover::NONE && m_Cover.heavy))
			pev->button |= IN_DUCK;
		if (stance == cover::DOWN)
			pev->button &= ~IN_ATTACK;   // his rounds would go into the cover
	}

	// with the enemy in sight the bot aims as ever
	if (fNow - m_Cover.seenAt <= cover::LOOK_EVERY * 1.5f)
	{
		m_Cover.ownView = false;
		return;
	}

	const Vector vTo = bFires ? Vector(m_Cover.aim[0], m_Cover.aim[1], m_Cover.aim[2]) : Vector(m_Cover.at[0], m_Cover.at[1], m_Cover.at[2]);
	Vector vWant = UTIL_VecToAngles(vTo - GetGunPosition());

	if (vWant.x > 180.0f)
		vWant.x -= 360.0f;

	vWant.x = -vWant.x;   // the view's pitch is the other way round

	if (!m_Cover.ownView)
	{
		m_Cover.ownView = true;
		m_Cover.pitch = pev->v_angle.x;
		m_Cover.yaw = pev->v_angle.y;
		m_Cover.viewAt = fNow;
	}

	const float fMost = COVER_TURN * std::min(std::max(fNow - m_Cover.viewAt, 0.0f), 0.2f);

	m_Cover.viewAt = fNow;
	m_Cover.pitch = cover::turn(m_Cover.pitch, vWant.x, fMost);
	m_Cover.yaw = cover::turn(m_Cover.yaw, vWant.y, fMost);

	const float fOldYaw = pev->angles.y;

	pev->v_angle.x = m_Cover.pitch;
	pev->v_angle.y = m_Cover.yaw;
	pev->v_angle.z = 0.0f;
	UTIL_FixAngles(&pev->v_angle);
	pev->angles = pev->v_angle;
	cover::keepWay(fOldYaw, pev->angles.y, m_fMoveSpeed, m_fStrafeSpeed);

	// it fires once it looks there
	if (bFires && std::fabs(cover::turn(0.0f, vWant.y - m_Cover.yaw, 180.0f)) < 4.0f && std::fabs(vWant.x - m_Cover.pitch) < 4.0f &&
		cover::burst(fNow - m_Cover.fireFrom))
		pev->button |= IN_ATTACK;
	else
		pev->button &= ~IN_ATTACK;
}

bool CBot::VehThink()
{
	edict_t* pVeh = pev->owner;

	if (pVeh == nullptr || !(pev->effects & EF_NODRAW) || !StratIsVehicle(pVeh) || pVeh->v.iuser3 != 0)
		return false;

	const int iIndex = ENTINDEX(m_pEdict);

	if (iIndex < 1 || iIndex > MAX_PLAYERS)
		return false;

	VehBot& vb = g_VehBot[iIndex];
	const float fNow = gpGlobals->time;

	if (vb.fSeen > fNow)
		vb = VehBot();

	vb.fSeen = fNow;

	// ride: nothing moves it, nothing presses use or jump
	m_fMoveSpeed = 0.0f;
	m_fStrafeSpeed = 0.0f;
	m_fUpSpeed = 0.0f;
	m_fHoldAttackTime = 0.0f;
	m_fEndJumpTime = 0.0f;
	m_fEndDuckTime = 0.0f;
	pev->button = 0;
	m_pEnemy = nullptr;

	const int iType = pVeh->v.iuser1;

	// CHANGE 43: the guns of a flying machine; its pilot is flown by reTS as a driver is driven, and only fires the Gunship's rocket pods
	if (air::flies(iType))
	{
		if (CVAR_GET_FLOAT("rcbot_st_air") > 0.0f)
			AirGunThink(pVeh, VehSeatOf(pVeh, m_pEdict));
		return true;
	}

	// CHANGE 32: the tank's driver with the gunner's seat empty lays the turret (reTS's pilot drives; the bot presses no key of driving)
	const int iRole = objplan::vehRoleNow(iType, VehSeatOf(pVeh, m_pEdict), pVeh->v.euser2 != nullptr);

	// CHANGE 32: the artillery's gunner fires on the side's marks, by the piece's state (it aims at nothing it sees)
	if (iRole == objplan::SR_ARTY)
	{
		if (objplan::vehArtyFires(static_cast<int>(pVeh->v.vuser2.y + 0.5f), static_cast<int>(pVeh->v.vuser2.z + 0.5f), pVeh->v.impulse,
			CVAR_GET_FLOAT("st_designator") > 0.0f && CVAR_GET_FLOAT("st_designator_bots") > 0.0f))
			pev->button |= IN_ATTACK;
		return true;
	}

	if (!objplan::vehSeatFires(iRole))
		return true;

	// CHANGE 46: the seat's gun as the vehicle has it; rcbot_st_gunners 0, or a gun not known here: as before, at the target's middle
	const ground::Gun* pGun = CVAR_GET_FLOAT("rcbot_st_gunners") > 0.0f ? ground::gunOf(iType, iRole == objplan::SR_GUN) : nullptr;
	const air::Hull hull = { AirVec(pVeh->v.origin), pVeh->v.angles.x, pVeh->v.angles.y, pVeh->v.angles.z };
	const float fTurret = -180.0f + pVeh->v.controller[0] * 360.0f / 255.0f;
	air::Aim now;

	if (pGun != nullptr)
		now = ground::aimNow(*pGun, pVeh->v.controller[pGun->yawByte], pVeh->v.controller[pGun->yawByte + 1]);

	const Vector vEye = pGun != nullptr ? AirBack(air::toWorld(hull, ground::eyeOf(*pGun, now, fTurret))) : pev->origin + pev->view_ofs;
	// CHANGE 47: what the seat's guns are (a design has others than the type), and which have ammunition left or a missile to lead
	const float fLoads = CVAR_GET_FLOAT("h9_veh_tank_reload");
	const ground::Fit fit = pGun != nullptr ? ground::fitOf(*pGun, pVeh->v.weapons, fLoads > 0.0f ? std::max(1.0f, std::min(fLoads, 30.0f)) : 3.0f) : ground::Fit();
	bool bUse[2] = { false, false };
	bool bLeads = false;

	for (int i = 0; i < fit.n; i++)
	{
		const bool bInAir = ground::leads(fit.gun[i], fNow, vb.fShell[i], vb.fFly[i]);

		bUse[i] = bInAir || VehAmmo(pVeh, fit.gun[i].index) > 0.0f;
		bLeads = bLeads || bInAir;
	}

	if (pGun != nullptr && !bUse[0] && !bUse[1])
	{
		vb.iTarget = 0;
		vb.fAimedSince = 0.0f;
		return true;   // no gun in its slot, or nothing left to fire
	}

	const int iFor = ground::forArmour(fit, bUse) ? objplan::VT_TANK : objplan::VT_APC;   // as the tank's gunner chooses, or as one with rounds only
	const float fRange = pGun != nullptr ? ground::rangeOf(fit, bUse) : objplan::vehRange(iType, iRole);

	if (vb.fNextLook <= fNow)
	{
		vb.fNextLook = fNow + objplan::VEH_TARGET_EVERY;

		const float fSight = pGun != nullptr ? HazeSight() : 0.0f;
		edict_t* pBest = nullptr;
		int iBestKind = 0;
		float fBestScore = 0.0f;
		edict_t* pEnt = nullptr;

		while ((pEnt = UTIL_FindEntityInSphere(pEnt, vEye, fRange)) != nullptr)
		{
			if (pEnt == m_pEdict || pEnt == pVeh || pEnt->free || pEnt->v.takedamage == DAMAGE_NO)
				continue;

			int iKind;

			if (StratIsVehicle(pEnt))
			{
				if (!StratVehicleIsEnemy(pEnt, pev->team))
					continue;

				iKind = objplan::VTK_VEHICLE;
			}
			else if (std::strcmp(STRING(pEnt->v.classname), "st_building") == 0 || std::strcmp(STRING(pEnt->v.classname), "turret") == 0)
			{
				int iBKind = 0;
				int iBState = 0;

				StratKindState(pEnt, iBKind, iBState);

				if (objplan::isBarricade(iBKind) || !IsEnemy(pEnt))
					continue;

				iKind = objplan::VTK_BUILDING;
			}
			else if ((pEnt->v.flags & (FL_CLIENT | FL_MONSTER)) != 0)
			{
				if ((pEnt->v.effects & EF_NODRAW) || !EntityIsAlive(pEnt) || !IsEnemy(pEnt))
					continue;

				iKind = objplan::VTK_INFANTRY;
			}
			else
				continue;

			const Vector vAt = (pEnt->v.absmin + pEnt->v.absmax) * 0.5f;
			// what the gun cannot be laid on, and what haze or smoke hides, is no target (CHANGE 46)
			if (pGun != nullptr && (!((bUse[0] && ground::shotReaches(*pGun, fit.gun[0], hull, AirVec(vAt), now, fTurret, 0.5f)) ||
				(bUse[1] && ground::shotReaches(*pGun, fit.gun[1], hull, AirVec(vAt), now, fTurret, 0.5f))) || haze::hides(fSight, (vAt - vEye).Length()) || SmokeBetween(vEye, vAt)))
				continue;

			TraceResult tr;

			UTIL_TraceLine(vEye, vAt, dont_ignore_monsters, ignore_glass, pGun != nullptr ? pVeh : m_pEdict, &tr);

			if (tr.flFraction < 1.0f && tr.pHit != pEnt)
				continue;

			float fScore = pGun != nullptr ? objplan::vehTargetScore((vAt - vEye).Length(), iKind, iFor, objplan::SR_GUNNER)
				: objplan::vehTargetScore((vAt - vEye).Length(), iKind, iType, iRole);

			if (bLeads && ENTINDEX(pEnt) == vb.iTarget)
				fScore = -1.0f;   // a missile is on its way to it: it is led there

			if (pBest == nullptr || fScore < fBestScore)
			{
				pBest = pEnt;
				iBestKind = iKind;
				fBestScore = fScore;
			}
		}

		const int iBest = pBest != nullptr ? ENTINDEX(pBest) : 0;

		if (iBest != vb.iTarget)
		{
			vb.iTarget = iBest;
			vb.iTargetKind = iBestKind;
			vb.fAimedSince = iBest ? fNow : 0.0f;
		}
	}

	edict_t* pTarget = vb.iTarget ? INDEXENT(vb.iTarget) : nullptr;

	if (pTarget == nullptr || pTarget->free)
	{
		vb.iTarget = 0;
		vb.fAimedSince = 0.0f;
		return true;
	}

	if (pGun != nullptr)
	{
		GroundGunThink(pVeh, *pGun, fit, bUse, pTarget, now, fTurret);
		return true;
	}

	// look at it: the player's view pitch is the other way up from UTIL_VecToAngles'
	const Vector vAt = (pTarget->v.absmin + pTarget->v.absmax) * 0.5f;
	Vector vAngles = UTIL_VecToAngles(vAt - vEye);

	UTIL_FixAngles(&vAngles);
	pev->v_angle = Vector(-vAngles.x, vAngles.y, 0.0f);
	pev->angles = pev->v_angle;
	pev->ideal_yaw = vAngles.y;
	pev->idealpitch = -vAngles.x;

	if (objplan::vehMayFire(fNow, vb.fAimedSince))
	{
		pev->button |= IN_ATTACK;

		if (objplan::vehUseSecond(iType, iRole, vb.iTargetKind))
			pev->button |= IN_ATTACK2;
	}

	return true;
}

// THE GROUND VEHICLES' GUNS (CHANGE 46). The gunner looks where the gun has to point to meet a target that moves, from a vehicle that moves: a
// round a frame ahead, a shell as far ahead as it flies and as high as it falls. He fires when the gun, whose angles the vehicle publishes, points
// there, with nobody of his side in the line; with mp_friendlyfire on no shell either where it would burst beside his own men. At men the tank's
// gunner lays for the coaxial gun (attack2) while the cannon loads. The arithmetic is ground:: (bot_ground.h).
void CBot::GroundGunThink(edict_t* pVeh, const ground::Gun& gun, const ground::Fit& fit, const bool* pUse, edict_t* pTarget, const air::Aim& now, const float fTurret)
{
	VehBot& vb = g_VehBot[ENTINDEX(m_pEdict)];
	const float fNow = gpGlobals->time;
	const int iSide = pev->team;
	const air::Hull hull = { AirVec(pVeh->v.origin), pVeh->v.angles.x, pVeh->v.angles.y, pVeh->v.angles.z };
	const air::Vec vOwn = air::track(vb.own, ENTINDEX(pVeh), hull.at, fNow);
	const air::Vec vEye = air::toWorld(hull, ground::eyeOf(gun, now, fTurret));
	const air::Vec vPivot = air::toWorld(hull, ground::pivotOf(gun, now, fTurret));
	const air::Vec vMiddle = AirVec((pTarget->v.absmin + pTarget->v.absmax) * 0.5f);
	const bool bMan = (pTarget->v.flags & (FL_CLIENT | FL_MONSTER)) != 0;
	const air::Vec vMoves = (pTarget->v.flags & FL_CLIENT) != 0 ? AirVec(pTarget->v.velocity) : air::track(vb.target, vb.iTarget, vMiddle, fNow);
	const float fLate = std::max(gpGlobals->frametime, 0.02f);
	const float fHalf = std::max(std::min(pTarget->v.size.x, pTarget->v.size.y), 16.0f) * 0.5f;
	const bool bUse[2] = { pUse[0] && ground::shotReaches(gun, fit.gun[0], hull, vMiddle, now, fTurret, -1.0f),
		pUse[1] && ground::shotReaches(gun, fit.gun[1], hull, vMiddle, now, fTurret, -1.0f) };
	const int iGun = std::max(ground::next(fit, bUse, bMan, fNow, vb.fShell, vb.fFly), 0);
	const ground::Shot& shot = fit.gun[iGun];
	const bool bShell = shot.shell();
	const air::Vec vMuzzle = air::toWorld(hull, ground::onGun(gun, shot.muzzle, now, fTurret));
	float fFlight = 0.0f;
	// a missile flies to where the gun points: at the target itself, from the shot until it lands. The rest are led.
	const air::Vec vAim = bShell && !shot.guided ? ground::leadShell(vMuzzle, vMiddle, vMoves, vOwn, fLate, fFlight, shot.speed, shot.fall)
		: air::leadShot(vMiddle, vMoves, vOwn, fLate);

	if (shot.guided)
		fFlight = air::len(vMiddle - vMuzzle) / shot.speed;

	const air::Aim want = ground::aimAt(gun, hull, vAim, now, fTurret);
	TraceResult tr = {};

	const air::Vec vLook = air::lookFor(vEye, vPivot, vAim, [&](const air::Vec& from, const air::Vec& to)
	{
		TraceResult look;

		UTIL_TraceLine(AirBack(from), AirBack(to), dont_ignore_monsters, dont_ignore_glass, pVeh, &look);
		return look.fStartSolid ? from : AirVec(look.vecEndPos);
	}, gun.commander ? air::NEAREST : 0.0f);

	bool bFire = fFlight >= 0.0f && VehAmmo(pVeh, shot.index) > 0.0f && ground::reaches(gun, want, -1.0f) && air::laid(now, want, air::len(vAim - vPivot), bShell ? fHalf * 0.6f : fHalf);

	if (!bFire)
		vb.fLaid = 0.0f;
	else if (vb.fLaid <= 0.0f || vb.fLaid > fNow)
		vb.fLaid = fNow;

	if (bShell && fNow - vb.fLaid < ground::SHELL_STEADY)
		bFire = false;   // one shell in 3 s: not while the turret still sweeps

	if (bFire && bShell)
	{
		// where the target will be, along the shell's arc: the first thing met is the target, or close by it, and nothing of its own side
		const air::Vec vMeet = shot.guided ? vMiddle : vMiddle + (vMoves - vOwn) * (fLate + fFlight) + vOwn * fFlight;
		const int iParts = shot.fall * fFlight * fFlight > 400.0f ? 6 : 2;   // a grenade's way is bent: more pieces of it
		air::Vec vFrom = vMuzzle;

		for (int i = 1; i <= iParts; i++)
		{
			const air::Vec vTo = ground::arcAt(vMuzzle, vMeet, fFlight, static_cast<float>(i) / static_cast<float>(iParts), shot.fall);

			UTIL_TraceLine(AirBack(vFrom), AirBack(vTo), dont_ignore_monsters, dont_ignore_glass, pVeh, &tr);

			if (tr.fStartSolid || tr.flFraction < 1.0f)
				break;

			vFrom = vTo;
		}

		bFire = !tr.fStartSolid && (tr.pHit == nullptr || !AirIsOwn(tr.pHit, iSide)) &&
			(tr.flFraction >= 1.0f || tr.pHit == pTarget || (Vector(tr.vecEndPos) - AirBack(vMeet)).Length() < shot.blast * 0.6f);

		if (bFire && CVAR_GET_FLOAT("mp_friendlyfire") > 0.0f)
		{
			edict_t* pNear = nullptr;

			while (bFire && (pNear = UTIL_FindEntityInSphere(pNear, AirBack(vMeet), shot.blast)) != nullptr)
				bFire = (pNear->v.flags & (FL_CLIENT | FL_MONSTER)) == 0 || !AirIsOwn(pNear, iSide);
		}
	}
	else if (bFire)
	{
		// along the barrel as it points now: nobody of its own side first, and no wall
		const float fFar = air::len(vAim - vMuzzle);
		const air::Vec vTo = vMuzzle + air::dirWorld(hull, ground::gunWay(gun, now, fTurret)) * (fFar + 400.0f);

		UTIL_TraceLine(AirBack(vMuzzle), AirBack(vTo), dont_ignore_monsters, dont_ignore_glass, pVeh, &tr);
		bFire = !tr.fStartSolid && (tr.pHit == nullptr || !AirIsOwn(tr.pHit, iSide)) &&
			(tr.flFraction >= 1.0f || tr.pHit == pTarget || (Vector(tr.vecEndPos) - AirBack(vMuzzle)).Length() > fFar - 100.0f);
	}

	float fPitch, fYaw;

	air::viewAngles(vLook, fPitch, fYaw);
	pev->v_angle = Vector(fPitch, fYaw, 0.0f);
	pev->angles = pev->v_angle;
	pev->ideal_yaw = fYaw;
	pev->idealpitch = fPitch;

	if (!bFire || !objplan::vehMayFire(fNow, vb.fAimedSince))
		return;

	pev->button |= iGun == 0 ? IN_ATTACK : IN_ATTACK2;

	if (bShell && ground::shellShot(fNow, vb.fShell[iGun], shot.every))
	{
		vb.fShell[iGun] = fNow;
		vb.fFly[iGun] = fFlight;
	}
	else if (!bShell && fit.n > 1 && bUse[1 - iGun] && !fit.gun[1 - iGun].shell())
		pev->button |= IN_ATTACK | IN_ATTACK2;   // two guns of rounds on one mount
}

// THE FLYING MACHINES' GUNS (CHANGE 43). A bot at a door gun, at the Gunship's chin gun or in its pilot's seat (the rocket pods). It fires only at
// what its gun can reach from where the machine hangs now, that it sees with its own eyes (haze and smoke hide), that is worth the ammunition, and
// with nobody of its own side in the line, nor near where a rocket lands. The game turns the gun to where the gunner looks; the vehicle shows where
// the gun points, and the trigger waits until it points at the target. The arithmetic is air:: (bot_air.h).
void CBot::AirGunThink(edict_t* pVeh, const int iSeat)
{
	const air::Gun* pGun = air::gunOf(pVeh->v.iuser1, iSeat);

	if (pGun == nullptr)
		return;   // a passenger: it rides

	const air::Gun& gun = *pGun;
	VehBot& vb = g_VehBot[ENTINDEX(m_pEdict)];
	const float fNow = gpGlobals->time;
	const int iSide = pev->team;
	const air::Hull hull = { AirVec(pVeh->v.origin), pVeh->v.angles.x, pVeh->v.angles.y, pVeh->v.angles.z };
	const air::Vec vOwn = air::track(vb.own, ENTINDEX(pVeh), hull.at, fNow);
	const int iAmmo = static_cast<int>(gun.weapon == 0 ? pVeh->v.vuser1.x : gun.weapon == 1 ? pVeh->v.vuser1.y : gun.weapon == 2 ? pVeh->v.vuser1.z : pVeh->v.vuser2.x);
	air::Aim now;

	if (gun.yawByte >= 0)
		now = air::aimNow(gun, pVeh->v.controller[gun.yawByte], pVeh->v.controller[gun.yawByte + 1]);
	else if (gun.yawByte == -1)
		now = air::aimNow(gun, pVeh->v.blending[0], pVeh->v.blending[1]);

	const air::Vec vEye = air::toWorld(hull, gun.eyeTurns ? air::onGun(gun, gun.eye, now) : gun.eye);
	const air::Vec vPivot = air::toWorld(hull, gun.pivot);
	const Vector vEyeAt = AirBack(vEye);

	if (vb.fNextLook <= fNow || vb.fNextLook > fNow + 1.0f)
	{
		vb.fNextLook = fNow + objplan::VEH_TARGET_EVERY;

		const float fSight = HazeSight();
		edict_t* pBest = nullptr;
		int iBestKind = 0;
		float fBestScore = 0.0f;
		edict_t* pEnt = nullptr;

		while ((pEnt = UTIL_FindEntityInSphere(pEnt, vEyeAt, air::rangeOf(gun.kind))) != nullptr)
		{
			if (pEnt == m_pEdict || pEnt == pVeh || pEnt->free || pEnt->v.takedamage == DAMAGE_NO)
				continue;

			int iKind;

			if (StratIsVehicle(pEnt))
			{
				if (!StratVehicleIsEnemy(pEnt, iSide))
					continue;

				iKind = air::vehicleClass(pEnt->v.iuser1);
			}
			else if (std::strcmp(STRING(pEnt->v.classname), "st_building") == 0 || std::strcmp(STRING(pEnt->v.classname), "turret") == 0)
			{
				int iBKind = 0;
				int iBState = 0;

				StratKindState(pEnt, iBKind, iBState);

				if (objplan::isBarricade(iBKind) || !IsEnemy(pEnt))
					continue;

				iKind = air::T_BUILDING;
			}
			else if ((pEnt->v.flags & (FL_CLIENT | FL_MONSTER)) != 0)
			{
				if ((pEnt->v.effects & EF_NODRAW) || !EntityIsAlive(pEnt) || !IsEnemy(pEnt))
					continue;

				iKind = air::T_MAN;
			}
			else
				continue;

			const Vector vAt = (pEnt->v.absmin + pEnt->v.absmax) * 0.5f;
			const float fDistance = (vAt - vEyeAt).Length();

			if ((gun.kind == air::GUN_PODS && fDistance < air::PODS_NEAREST) || (gun.kind == air::GUN_NOSE && fDistance < air::NOSE_NEAREST) || !air::inArc(gun, air::aimAt(gun, hull, AirVec(vAt)), 1.5f) ||
				haze::hides(fSight, fDistance) || SmokeBetween(vEyeAt, vAt))
				continue;

			int iMen = 1;

			if (gun.kind == air::GUN_PODS && iKind == air::T_MAN)
			{
				edict_t* pMan = nullptr;

				iMen = 0;

				while (iMen < air::PODS_MEN && (pMan = UTIL_FindEntityInSphere(pMan, vAt, 200.0f)) != nullptr)
					iMen += (pMan->v.flags & (FL_CLIENT | FL_MONSTER)) != 0 && !(pMan->v.effects & EF_NODRAW) && EntityIsAlive(pMan) && IsEnemy(pMan);
			}

			if (!air::worth(gun.kind, iKind, iAmmo, gun.load, iMen))
				continue;

			TraceResult tr;

			UTIL_TraceLine(vEyeAt, vAt, dont_ignore_monsters, ignore_glass, m_pEdict, &tr);

			if (tr.flFraction < 1.0f && tr.pHit != pEnt)
				continue;

			const float fScore = air::score(gun.kind, iKind, fDistance);

			if (pBest == nullptr || fScore < fBestScore)
			{
				pBest = pEnt;
				iBestKind = iKind;
				fBestScore = fScore;
			}
		}

		const int iBest = pBest != nullptr ? ENTINDEX(pBest) : 0;

		if (iBest != vb.iTarget)
		{
			vb.iTarget = iBest;
			vb.iTargetKind = iBestKind;
			vb.fAimedSince = iBest ? fNow : 0.0f;
		}
	}

	edict_t* pTarget = vb.iTarget ? INDEXENT(vb.iTarget) : nullptr;
	air::Vec vLook = air::dirWorld(hull, air::gunWay(gun, { 0.0f, gun.kind == air::GUN_PODS ? 0.0f : -10.0f }));   // nobody: out of the door
	bool bFire = false;

	if (pTarget == nullptr || pTarget->free || pTarget->v.takedamage == DAMAGE_NO)
	{
		vb.iTarget = 0;
		vb.fAimedSince = 0.0f;
	}
	else
	{
		const air::Vec vMiddle = AirVec((pTarget->v.absmin + pTarget->v.absmax) * 0.5f);
		const air::Vec vMoves = (pTarget->v.flags & FL_CLIENT) != 0 ? AirVec(pTarget->v.velocity) : air::track(vb.target, vb.iTarget, vMiddle, fNow);
		const float fLate = std::max(gpGlobals->frametime, 0.02f);
		const float fHalf = std::max(std::min(pTarget->v.size.x, pTarget->v.size.y), 16.0f) * 0.5f;
		TraceResult tr;

		if (gun.kind == air::GUN_PODS)
		{
			float fFlight = 0.0f;
			const air::Vec vAim = air::leadRocket(vPivot, vMiddle, vMoves, vOwn, fLate, fFlight);

			vLook = air::unit(vAim - vPivot);

			if (air::inArc(gun, air::aimAt(gun, hull, vAim), 0.5f))
			{
				// where they burst: at the target, or at what is before it, and then not at all
				UTIL_TraceLine(AirBack(vPivot), AirBack(vMiddle), dont_ignore_monsters, dont_ignore_glass, pVeh, &tr);
				bFire = tr.flFraction >= 1.0f || tr.pHit == pTarget || (Vector(tr.vecEndPos) - AirBack(vMiddle)).Length() < 120.0f;

				edict_t* pNear = nullptr;

				while (bFire && (pNear = UTIL_FindEntityInSphere(pNear, AirBack(vMiddle), air::PODS_CLEAR)) != nullptr)
					bFire = !AirIsOwn(pNear, iSide);
			}
		}
		else
		{
			const bool bNose = gun.kind == air::GUN_NOSE;   // CHANGE 67: a shell flies there, and bursts
			float fFlight = 0.0f;
			const air::Vec vAim = bNose ? air::leadNose(vPivot, vMiddle, vMoves, vOwn, fLate, fFlight) : air::leadShot(vMiddle, vMoves, vOwn, fLate);
			const air::Aim want = air::aimAt(gun, hull, vAim);

			vLook = air::lookFor(vEye, vPivot, vAim, [&](const air::Vec& from, const air::Vec& to)
			{
				TraceResult look;

				UTIL_TraceLine(AirBack(from), AirBack(to), dont_ignore_monsters, dont_ignore_glass, pVeh, &look);
				return look.fStartSolid ? from : AirVec(look.vecEndPos);
			});

			if (air::inArc(gun, want, 0.0f) && air::laid(now, want, air::len(vAim - vPivot), fHalf))
			{
				// along the barrel as it points now: nobody of its own side first, and no wall
				const air::Vec vMuzzle = air::toWorld(hull, air::onGun(gun, gun.muzzle, now));
				const air::Vec vTo = vMuzzle + air::dirWorld(hull, air::gunWay(gun, now)) * (air::len(vAim - vMuzzle) + 400.0f);

				UTIL_TraceLine(AirBack(vMuzzle), AirBack(vTo), dont_ignore_monsters, dont_ignore_glass, pVeh, &tr);
				bFire = !tr.fStartSolid && (tr.pHit == nullptr || !AirIsOwn(tr.pHit, iSide)) &&
					(tr.flFraction >= 1.0f || tr.pHit == pTarget || (Vector(tr.vecEndPos) - AirBack(vMuzzle)).Length() > air::len(vAim - vMuzzle) - 100.0f);

				edict_t* pNear = nullptr;

				while (bNose && bFire && (pNear = UTIL_FindEntityInSphere(pNear, AirBack(vMiddle), air::NOSE_CLEAR)) != nullptr)
					bFire = !AirIsOwn(pNear, iSide);
			}
		}
	}

	float fPitch, fYaw;

	air::viewAngles(vLook, fPitch, fYaw);
	pev->v_angle = Vector(fPitch, fYaw, 0.0f);
	pev->angles = pev->v_angle;
	pev->ideal_yaw = fYaw;
	pev->idealpitch = fPitch;

	if (bFire && air::mayFire(fNow, vb.fAimedSince))
		pev->button |= IN_ATTACK;
}

bool CBot::IsEnemy(edict_t* pEntity)
{
	//	int iUser3 = pEntity->v.iuser3;

	if (pEntity == m_pEdict)
		return false; // can't shoot self...!

	// a player in noclip is out of play: nobody's enemy (CHANGE 25)
	if ((pEntity->v.flags & FL_CLIENT) && pEntity->v.movetype == MOVETYPE_NOCLIP)
		return false;

	// a monster that fights players is every bot's enemy, a roamer's too (CHANGE 16)
	if (EntityIsHostileMonster(pEntity))
		return pEntity->v.takedamage != DAMAGE_NO && !(pEntity->v.effects & EF_NODRAW) && EntityIsAlive(pEntity);

	// Strategy (CHANGE 29): a neutral defender (a soldier of side 99) and a soldier of the other side are enemies on sight; one of its
	// own side is left to the rule below
	if (EntityIsSoldier(pEntity) && StratOn() && !IsRoamer())
	{
		const int iSoldierSide = pEntity->v.team;

		if (iSoldierSide == ST_NEUTRAL_SIDE || objplan::isFoe(pev->team, iSoldierSide))
			return pEntity->v.takedamage != DAMAGE_NO && !(pEntity->v.effects & EF_NODRAW) && EntityIsAlive(pEntity);
	}

	// one of Apollo RP's soldiers: the one that hurt it, and for a faction roamer the soldiers of the sides it is hostile to, a
	// roamer's rules before (CHANGE 23)
	if (EntityIsSoldier(pEntity))
		return SoldierIsEnemy(pEntity);

	// a roaming citizen fights only whoever hurt it in this life and, as an insurgent, the players
	// it is set against (RoamIsEnemy, CHANGE 8)
	if (IsRoamer())
		return RoamIsEnemy(pEntity);

	if (pEntity->v.takedamage == DAMAGE_NO)
		return false; // can't shoot it...

	if (pEntity->v.effects & EF_NODRAW)
		return false; // can't see it

	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_HL_RALLY:
		return false;
	case MOD_NS:
	{
		const int iBestWeaponId = m_Weapons.GetBestWeaponId(this, pEntity);

		if (iBestWeaponId <= 0)
			return false;

		if (pEntity->v.iuser3 == AVH_USER3_BREAKABLE)
		{
			const CBotWeapon* pBestWeapon = m_Weapons.GetWeapon(iBestWeaponId);

			if (pBestWeapon)
			{
				if (pBestWeapon->IsMelee())
				{
					if (EntityOrigin(pEntity).z > pev->origin.z + MAX_JUMP_HEIGHT)
						return false;
				}
			}

			return BotFunc_BreakableIsEnemy(pEntity, m_pEdict);
		}

		if (!EntityIsAlive(pEntity))
			return false;

		///////////////////////////
		//
		// For marine VS marines / aliens VS aliens
		if (gBotGlobals.IsConfigSettingOn(BOT_CONFIG_ABNORMAL_GAME))
		{
			return (EntityIsMarine(pEntity) || EntityIsAlien(pEntity)) && (pEntity->v.team && pEntity->v.team != pev->team);
		}
		//
		///////////////////////////

		if (IsAlien())
		{
			return EntityIsMarine(pEntity);
		}
		else if (IsMarine())
		{
			if (EntityIsAlien(pEntity))
			{
				if (!(pEntity->v.iuser4 & MASK_VIS_SIGHTED))
					return false;
				if (pEntity->v.iuser4 & MASK_VIS_DETECTED)
				{
					// detected but not seen
					//
				}
				return true;
			}
		}
	}

	break;
	case MOD_DMC:
	{
		if (!EntityIsAlive(pEntity))
			return false;

		if (!gBotGlobals.m_bTeamPlay)
			return pEntity->v.flags & FL_CLIENT;
		if (pEntity->v.flags & FL_CLIENT)  // different model for team play
		{
			char* infobuffer1 = (*g_engfuncs.pfnGetInfoKeyBuffer)(m_pEdict);
			char* infobuffer2 = (*g_engfuncs.pfnGetInfoKeyBuffer)(pEntity);

			const char* model1 = g_engfuncs.pfnInfoKeyValue(infobuffer1, "model");
			const char* model2 = g_engfuncs.pfnInfoKeyValue(infobuffer2, "model");

			return !FStrEq(model1, model2);
		}
	}
	break;
	case MOD_BUMPERCARS:
		if (!EntityIsAlive(pEntity))
			return false;

		if (pEntity->v.flags & FL_MONSTER && !std::strcmp("monster_human_grunt", STRING(pEntity->v.classname)))
			return true;

		return pEntity->v.flags & FL_CLIENT;
	case MOD_TS:
		if (!EntityIsAlive(pEntity))
			return false;

		if (pEntity->v.flags & FL_CLIENT)
		{
			// Cloak, before even teams. Recon's .cloak (ts_matchmode.sma set_cloak()) is a
			// shimmer, not EF_NODRAW, so the generic "can't see it" gate above never catches
			// it. rendercolor is the only render state that plugin ever sets to this exact
			// blue -- not rendermode or renderfx, both of which are shared with other hidden
			// states (spectating, warmup) and would misfire on those too. Checked ahead of
			// the team comparison below: for an enemy-team cloaked player, that check alone
			// would already return true before a later-placed cloak check could ever run.
			if (pEntity->v.rendercolor == Vector(40, 120, 255))
				return false;

			// The spared and the wanted of Apollo RP, ahead of the teams (CHANGE 20).
			if (LawSpares(pEntity))
				return false;

			if (LawWants(pEntity, pev->team))
				return true;

			// Teams, before anything else.
			//
			// Everything below decides whether two players share a side by comparing their
			// MODEL STRINGS -- teammates only when the models are identical. mp_teammodels
			// takes a list per team, so several models on one side is normal and every such
			// pair reads as an enemy. That is why bots hunt their own team in TS.
			//
			// Deliberately OUTSIDE the isMapType(NON_TS_TEAMPLAY) || m_bTeamPlay gate just
			// below. Inside it, this is dead code whenever that flag is false -- and that
			// flag is set by code which compares instead of assigning, so it cannot be
			// relied on. Fixing the flag instead would switch on team-join, team-balance
			// and squad paths this mod has never run.
			//
			// pev->team is the engine's own field. Stock TS leaves it 0, so this is skipped
			// and nothing changes; a plugin that owns the teams sets it, and then it is
			// simply correct.
			if (pev->team > 0 && pEntity->v.team > 0)
				return pev->team != pEntity->v.team;

			// TS's own capture game: the sides are TS's teams, which no plugin stamps and the stock rule below cannot tell
			// (CHANGE 12). Where the game is not played, or a side is not known, the rule below decides.
			const int iEnemies = BriefEnemies(m_pEdict, pEntity);

			if (iEnemies >= 0)
				return iEnemies != 0;

			if (gBotGlobals.isMapType(NON_TS_TEAMPLAY) || gBotGlobals.m_bTeamPlay)
			{
				char* infobuffer1 = (*g_engfuncs.pfnGetInfoKeyBuffer)(m_pEdict);
				char* infobuffer2 = (*g_engfuncs.pfnGetInfoKeyBuffer)(pEntity);
				// Read where the engine keeps them, whatever their length (CHANGE 55)
				const char* model1 = g_engfuncs.pfnInfoKeyValue(infobuffer1, "model");
				const char* model2 = g_engfuncs.pfnInfoKeyValue(infobuffer2, "model");

				return std::strcmp(model1, model2) != 0;
			}

			return true;
		}
		else
		{
			const char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));

			// A sentry turret (ts_matchmode.sma's .turret): the other side's, never one's own. The plugin
			// stamps it with its side in pev->team, as it does every player, and keeps its health there
			// while it stands. Ahead of the breakable rule, which shoots one whenever anybody is near it.
			if (std::strcmp(szClassname, "turret") == 0)
				return pev->team > 0 && pEntity->v.team > 0 && pev->team != pEntity->v.team;

			// A building of Strategy (st_build's st_building: a frame, a building, a barricade, the command truck): the other side's,
			// as its turret is; a barricade only when it stands in the way (CHANGE 29). Only while the map is played as Strategy.
			// Out of a Strategy match none is an enemy: one never falls to the breakable rules below (CHANGE 33).
			if (std::strcmp(szClassname, "st_building") == 0)
				return StratOn() && StratBuildingIsEnemy(pEntity, pev->team, pEntity == m_pBlockingDoor &&
					m_fBlockingDoorTime + BLOCKING_DOOR_MEMORY > gpGlobals->time);

			// A vehicle of Strategy (CHANGE 31): the other side's, standing; shot, as a building, when nobody else is in sight. Never
			// the bot's own side's, nobody's, or any out of a Strategy match (CHANGE 33: objplan::vehIsEnemy).
			if (StratIsVehicle(pEntity))
				return StratOn() && StratVehicleIsEnemy(pEntity, pev->team);

			if (std::strcmp(szClassname, "func_breakable") == 0)
			{
				edict_t* pPlayer = nullptr;
				const Vector origin = EntityOrigin(pEntity);

				while ((pPlayer = UTIL_FindEntityInSphere(pPlayer, origin, 200)) != nullptr)
				{
					if (pPlayer->v.flags & FL_CLIENT)
					{
						if (pPlayer == m_pEdict)
						{
							if (DistanceFrom(origin) < 80)
								break;
						}
						else
							break;
					}
				}

				return (m_iTS_State != TS_State_Stunt && pPlayer == m_pEdict || pPlayer != m_pEdict && pPlayer != nullptr &&
					IsInVisibleList(pPlayer) && IsEnemy(pPlayer)) && BotFunc_BreakableIsEnemy(pEntity, m_pEdict);
			}

			// the breakable door between this bot and its next waypoint, while it still stands
			if (pEntity == m_pBlockingDoor)
			{
				return m_fBlockingDoorTime + BLOCKING_DOOR_MEMORY > gpGlobals->time &&
					pEntity->v.takedamage != DAMAGE_NO && pEntity->v.solid != SOLID_NOT &&
					!(pEntity->v.effects & EF_NODRAW);
			}
		}

		break;
	case MOD_RC:
	case MOD_RC2:
		if (!EntityIsAlive(pEntity))
			return false;

		if (pEntity->v.flags & FL_CLIENT)
			return true;

		if (pEntity->v.flags & FL_MONSTER)
		{
			const char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));

			if (FStrEq(szClassname, "monster_barney"))
				return false;
			if (FStrEq(szClassname, "monster_scientist"))
				return false;
			if (FStrEq(szClassname, "monster_gman"))
				return false;
			if (FStrEq(szClassname, "monster_furniture"))
				return false;
			if (FStrEq(szClassname, "monster_tentacle"))
				return false;

			return true;
		}
		break;
		/*case MOD_TFC:
		{
			if (!EntityIsAlive(pEntity))
				return false;

			if (pEntity->v.playerclass == TFC_CLASS_SPY)
			{
				if (ThinkSpyOnTeam(pEntity))
					return false;
				else
					return true;
			}

			int pentTeam = pEntity->v.team;

			if (!pentTeam)
			{
				if (pEntity->v.flags & FL_MONSTER) // could be a sentry/teleport/dispenser
				{
					char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));

					if (FStrEq(szClassname, "building_sentrygun") ||
						FStrEq(szClassname,"building_dispenser") ||
						FStrEq(szClassname, "building_teleporter")
						)
					{
						pentTeam = gBotGlobals.TFC_getTeamViaColorMap(pEntity);
					}
					else if (FStrEq(szClassname, "building_dispenser"))
						return false;
				}
			}

			if (pentTeam)
			{
				if (gBotGlobals.TFC_teamsAreAllies(m_iTeam, pentTeam))
					return false;

				if (m_bHasFlag)
				{
					if (m_vGoalOrigin.IsVectorSet())
					{
						return pev->team != pentTeam && (pEntity->v.flags & FL_MONSTER || (m_vGoalOrigin.GetVector() - pEntity->v.origin).Length() < DistanceFrom(m_vGoalOrigin.GetVector()));
					}
				}

				return pev->team != pentTeam;
			}
		}
		break;*/
	case MOD_GEARBOX:
	{
		const char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));

		// bot cant see next waypoint, breakable could be blocking it
		if (!HasCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT))
		{
			if (std::strcmp(szClassname, "func_breakable") == 0)
			{
				return BotFunc_BreakableIsEnemy(pEntity, m_pEdict);
			}
		}

		if (!EntityIsAlive(pEntity))
			return false;
		if (!gBotGlobals.m_bTeamPlay)
			return pEntity->v.flags & FL_CLIENT;
		if (pEntity->v.flags & FL_CLIENT &&
			(std::strncmp("op4ctf_", STRING(gpGlobals->mapname), 7) == 0 ||
				std::strncmp("op4cp_", STRING(gpGlobals->mapname), 6) == 0))
		{
			// code from Sandbot by tschumann
			//char* infobuffer = GET_INFOKEYBUFFER(pEntity);
			//std::strcpy(szClassname, INFOKEY_VALUE(infobuffer, "model"));

			if (!std::strcmp(szClassname, "ctf_barney") || !std::strcmp(szClassname, "cl_suit") || !std::strcmp(szClassname, "ctf_gina") ||
				!std::strcmp(szClassname, "ctf_gordon") || !std::strcmp(szClassname, "otis") || !std::strcmp(szClassname, "ctf_scientist"))
			{
				return TEAM_BLACK_MESA;
			}
			if (!std::strcmp(szClassname, "beret") || !std::strcmp(szClassname, "drill") || !std::strcmp(szClassname, "grunt") ||
				!std::strcmp(szClassname, "recruit") || !std::strcmp(szClassname, "shephard") || !std::strcmp(szClassname, "tower"))
			{
				return TEAM_OPPOSING_FORCE;
			}
			// different teams are enemies
			return pEntity->v.flags & FL_CLIENT && GetTeam() != UTIL_GetTeam(pEntity);
		}
		if (pEntity->v.flags & FL_CLIENT)  // different model for team play
		{
			char* infobuffer1 = (*g_engfuncs.pfnGetInfoKeyBuffer)(m_pEdict);
			char* infobuffer2 = (*g_engfuncs.pfnGetInfoKeyBuffer)(pEntity);

			const char* model1 = g_engfuncs.pfnInfoKeyValue(infobuffer1, "model");
			const char* model2 = g_engfuncs.pfnInfoKeyValue(infobuffer2, "model");

			return !FStrEq(model1, model2);
		}
	}
	break;
	case MOD_HL_DM:
	{
		const char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));

		// bot cant see next waypoint, breakable could be blocking it
		if (!HasCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT))
		{
			if (std::strcmp(szClassname, "func_breakable") == 0)
			{
				return BotFunc_BreakableIsEnemy(pEntity, m_pEdict);
			}
		}

		if (!EntityIsAlive(pEntity))
			return false;
		if (!gBotGlobals.m_bTeamPlay)
			return pEntity->v.flags & FL_CLIENT;
		if (pEntity->v.flags & FL_CLIENT)  // different model for team play
		{
			char* infobuffer1 = (*g_engfuncs.pfnGetInfoKeyBuffer)(m_pEdict);
			char* infobuffer2 = (*g_engfuncs.pfnGetInfoKeyBuffer)(pEntity);

			const char* model1 = g_engfuncs.pfnInfoKeyValue(infobuffer1, "model");
			const char* model2 = g_engfuncs.pfnInfoKeyValue(infobuffer2, "model");

			return !FStrEq(model1, model2);
		}
	}
	break;
	case MOD_BG:
	{
		const char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));

		// bot cant see next waypoint, breakable could be blocking it
		if (!HasCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT))
		{
			if (std::strcmp(szClassname, "func_breakable") == 0)
			{
				return BotFunc_BreakableIsEnemy(pEntity, m_pEdict);
			}
		}
		// different teams are enemies
		return pEntity->v.flags & FL_CLIENT && GetTeam() != UTIL_GetTeam(pEntity);
	}
	/*case MOD_SVENCOOP:
	{
		char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));
		int iBestWeapon;
		CBotWeapon* pWeapon;
		entvars_t* pEnemypev = &pEntity->v;

		if (pEnemypev->flags & FL_CLIENT)
			return false;

		if (!EntityIsAlive(pEntity))
			return false;

		if ((iBestWeapon = m_Weapons.GetBestWeaponId(this, pEntity)) <= 0)
			return false;

		pWeapon = m_Weapons.GetWeapon(iBestWeapon);

		if (pEnemypev->flags & FL_MONSTER)
		{
			CBaseEntity* pEnt = static_cast<CBaseEntity*>(GET_PRIVATE(pEntity));

			int iClass = pEnt->Classify();

			switch (iClass)
			{
			case CLASS_NONE:
			case CLASS_PLAYER:
			case CLASS_HUMAN_PASSIVE:
			case CLASS_INSECT:
			case CLASS_PLAYER_ALLY:
				//if ( UTIL_FriendlyHatesPlayer(pEntity,m_pEdict) )
				//	return true;
			case CLASS_PLAYER_BIOWEAPON: // hornets and snarks.launched by players
			case CLASS_ALIEN_BIOWEAPON:
			{
				return false;
			}
			case CLASS_MACHINE:
			{
				if (FStrEq("monster_turret", szClassname))
				{
					if (!pEnemypev->sequence)
						return false;
				}
				return true;
			}
			case CLASS_ALIEN_PASSIVE:
			case CLASS_BARNACLE:
			case CLASS_ALIEN_MILITARY:
			case CLASS_ALIEN_MONSTER:
			case CLASS_ALIEN_PREY:
			case CLASS_ALIEN_PREDATOR:
			case CLASS_HUMAN_MILITARY:
				return true;
			default:
				break;
			}

			if (FStrEq(szClassname, "monster_generic"))
				return false;
			else if (FStrEq(szClassname, "monster_tentacle")) // tentacle things dont die
				return false;

			return true;
		}
		else if (std::strcmp(szClassname, "func_breakable") == 0)
		{
			return BotFunc_BreakableIsEnemy(pEntity, m_pEdict);

			// i. explosives required to blow breakable
			// ii. OR is not a world brush (non breakable) and can be broken by shooting
			if ( !(pEnemypev->flags & FL_WORLDBRUSH) && !(pEntity->v.spawnflags & SF_BREAK_TRIGGER_ONLY) )
			{
				Vector vSize = pEnemypev->size;

				if ( (*STRING(pEnemypev->target)) ||
					 (vSize.x > 24) ||
					 (vSize.y > 24) ||
					 (vSize.z > 36) )
				{
					// Only shoot breakables that are bigger than me (crouch size)
					// or that target something...
					return true;
				}
			}
		}
		else if (std::strcmp(szClassname, "func_button") == 0)
		{
			if (m_fNextShootButton < gpGlobals->time)
			{
				if (!pEntity->v.frame && pEntity->v.health > 0)
				{
					//m_fNextShootButton = gpGlobals->time + RANDOM_FLOAT(1.0f,2.0f);

					return true;
				}
			}
		}
	}
	break;*/
	}

	return false;
}

//////////////////////////////////////////////////////////////////////////////
// FOLLOW COMMAND FOR TS
//
// Called by the plugin (or console command) to make this bot follow a specific player.
// When following, the bot uses the existing BOT_TASK_FOLLOW_LEADER task and will
// attack enemies while staying with the leader. Unfollow restores normal patrol behavior.
void CBot::SetFollowTarget(edict_t* pTarget)
{
	if (!pTarget || !EntityIsAlive(pTarget))
	{
		// Clear follow target - bot returns to normal patrol
		m_pSquadLeader = nullptr;
		if (m_stSquad)
		{
			gBotGlobals.m_Squads.removeSquadMember(m_stSquad, m_pEdict);
			m_stSquad = nullptr;
		}
		m_Tasks.RemoveSimilarTask(BOT_TASK_FOLLOW_LEADER);
		return;
	}

	// Don't follow enemies
	if (IsEnemy(pTarget))
		return;

	// Set as squad leader
	m_pSquadLeader = pTarget;

	// Create or join a squad with the leader
	if (!m_stSquad)
	{
		m_stSquad = gBotGlobals.m_Squads.createSquad(m_pEdict, pTarget);
		if (m_stSquad)
		{
			m_stSquad->SetCombatType(COMBAT_COMBAT);
			m_stSquad->ChangeFormation(SQUAD_FORM_WEDGE);
		}
	}
	else if (m_stSquad->GetLeader() != pTarget)
	{
		// Switch squads
		gBotGlobals.m_Squads.removeSquadMember(m_stSquad, m_pEdict);
		m_stSquad = gBotGlobals.m_Squads.createSquad(m_pEdict, pTarget);
		if (m_stSquad)
		{
			m_stSquad->SetCombatType(COMBAT_COMBAT);
			m_stSquad->ChangeFormation(SQUAD_FORM_WEDGE);
		}
	}

	// Add the follow leader task (high priority)
	const int iNewScheduleId = m_Tasks.GetNewScheduleId();
	AddPriorityTask(CBotTask(BOT_TASK_FOLLOW_LEADER, iNewScheduleId, pTarget));
}

// Console command: rcbot follow <bot_index> <player_index>
// Makes a bot follow a player (or stop following if player_index = 0)
void CBot::ConsoleCommandFollow(const char* szArgs)
{
	if (!szArgs || !szArgs[0])
		return;

	char szBotIdx[16], szPlayerIdx[16];
	if (std::sscanf(szArgs, "%15s %15s", szBotIdx, szPlayerIdx) < 2)
		return;

	int iBotIdx = std::atoi(szBotIdx);
	int iPlayerIdx = std::atoi(szPlayerIdx);

	if (iBotIdx < 1 || iBotIdx > gpGlobals->maxClients)
		return;

	edict_t* pBot = INDEXENT(iBotIdx);
	if (!pBot || !(pBot->v.flags & FL_FAKECLIENT))
		return;

	CBot* pBotPtr = gBotGlobals.GetBot(pBot);
	if (!pBotPtr)
		return;

	if (iPlayerIdx == 0)
	{
		// Unfollow
		pBotPtr->SetFollowTarget(nullptr);
		return;
	}

	if (iPlayerIdx < 1 || iPlayerIdx > gpGlobals->maxClients)
		return;

	edict_t* pPlayer = INDEXENT(iPlayerIdx);
	if (!pPlayer || !(pPlayer->v.flags & FL_CLIENT))
		return;

	pBotPtr->SetFollowTarget(pPlayer);
}

//////////////////////////////////////////////////////////////////////////////
// NON-CLASS RELATED FUNCTIONS

bool BotFunc_IsLongRangeWeapon(const int iId)
{
	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_NS:
		switch (static_cast<int>(iId))
		{
		case static_cast<int>(NSWeapon::CLAWS):
		case static_cast<int>(NSWeapon::SPIT):
		case static_cast<int>(NSWeapon::SPIKE):
		case static_cast<int>(NSWeapon::BITE):
		case static_cast<int>(NSWeapon::BITE2):
		case static_cast<int>(NSWeapon::SWIPE):
			return false;
		case static_cast<int>(NSWeapon::PISTOL):
		case static_cast<int>(NSWeapon::MG):
		case static_cast<int>(NSWeapon::SONIC):
		case static_cast<int>(NSWeapon::HMG):
		case static_cast<int>(NSWeapon::GRENADE_GUN):
		case static_cast<int>(NSWeapon::SPORES):
		case static_cast<int>(NSWeapon::METABOLIZE):
		case static_cast<int>(NSWeapon::PARASITE):
		case static_cast<int>(NSWeapon::DIVINEWIND):
		case static_cast<int>(NSWeapon::LEAP):
		case static_cast<int>(NSWeapon::UMBRA):
		case static_cast<int>(NSWeapon::PRIMALSCREAM):
		case static_cast<int>(NSWeapon::BILEBOMB):
		case static_cast<int>(NSWeapon::ACIDROCKET):
		case static_cast<int>(NSWeapon::HEALINGSPRAY):
		case static_cast<int>(NSWeapon::GRENADE):
		case static_cast<int>(NSWeapon::STOMP):
		case static_cast<int>(NSWeapon::DEVOUR):
			return true;
		default:
			return false;
		}
	default:
		return false;
	}

	//return false; //unreachable? [APG]RoboCop[CL]
}

// TODO: crap function, doesn't work argh!
// USE STRDUP() INSTEAD!!!
/*
void BotFunc_StringCopy(char *szCopyTo, const char *szCopyFrom)
// Copy a string to an uninitialised string pointer
// First initialise pointer, then copy.
{
	szCopyTo = (char*)std::malloc((sizeof(char)*std::strlen(szCopyFrom))+1);
	std::strcpy(szCopyTo,szCopyFrom);
}
*/

bool EntityIsBuildable(const edict_t* pEdict)
{
	if (pEdict->v.iuser3 == AVH_USER3_HIVE)
		return false;

	return pEdict->v.iuser4 & MASK_BUILDABLE;
}

bool CBot::CanBuild(const edict_t* pEdict, int* metal)
{
	if (gBotGlobals.IsNS())
	{
		return EntityIsBuildable(pEdict);
	}
	/*else if (gBotGlobals.IsMod(MOD_TFC))
	{
		if (pEdict->v.flags & FL_MONSTER)
		{
			if (FStrEq(STRING(pEdict->v.classname), "building_sentrygun"))
			{
				if (gBotGlobals.TFC_getTeamViaColorMap(pEdict) == pev->team && UTIL_SentryLevel(pEdict) < 3)
				{
					if (metal)
						*metal = 130;

					return true;
				}
			}
		}

		if (metal)
			*metal = 10;

		return (int)pev->health < pev->max_health&& pEdict->v.flags& FL_MONSTER&& pev->team == gBotGlobals.
			TFC_getTeamViaColorMap(pEdict);
	}*/

	return true;
}

bool EntityIsAlive(const edict_t* pEdict)
{
	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_NS:
		if (pEdict->v.iuser3 == AVH_USER3_HIVE)
			return !UTIL_CanBuildHive(&pEdict->v);
		break;
	case MOD_TS:
		// A TS breakable door (one with "maxdamage") keeps its damage in a count of its own, never
		// in health: it stands until TS shatters it, which sets it DEAD_DEAD and DAMAGE_NO.
		if (std::strncmp(STRING(pEdict->v.classname), "func_door", 9) == 0)
			return pEdict->v.deadflag == DEAD_NO && pEdict->v.takedamage != DAMAGE_NO;
		break;
	default:
		break;
	}

	return pEdict->v.deadflag == DEAD_NO &&
		pEdict->v.health > 0;
}

void BugMessage(edict_t* pEntity, const char* fmt, ...)
{
	va_list argptr;
	static char string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	BotMessage(pEntity, 0, "%s%s%s%s", "BUG: ", string, " Report bugs to : ", BOT_AUTHOR);

	UTIL_LogPrintf("%s%s%s%s", "BUG: ", string, " Report bugs to : ", BOT_AUTHOR);
}

void AssertMessage(const bool bAssert, char* fmt, ...)
{
	if (!bAssert)
	{
		va_list argptr;
		static char string[1024];

		va_start(argptr, fmt);
		vsnprintf(string, sizeof(string), fmt, argptr);
		va_end(argptr);

		BugMessage(nullptr, "Assertion Failed : %s", string);
	}
}

void DebugMessage(const int iDebugLevel, edict_t* pEntity, const int errorlevel, const char* fmt, ...)
{
	va_list argptr;
	static char string[1024];
	char szDebugMsg[32];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	switch (iDebugLevel)
	{
	case BOT_DEBUG_TOUCH_LEVEL:
		// Bot touched object
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:TOUCH]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_THINK_LEVEL:
		// Bot thinks
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:THINK]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_HEAR_LEVEL:
		// Bot hears a sound
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:HEAR]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_MESSAGE_LEVEL:
		// Bot recieves net message
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:MESSAGE]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_BLOCK_LEVEL:
		// Bot blocks object
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:BLOCK]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_MOVE_LEVEL:
		// Bot moves somewhere
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:MOVE]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_AIM_LEVEL:
		// Bot aims at something
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:AIM]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_NAV_LEVEL:
		// Bot touches/finds waypoints
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:NAV]=>", BOT_DEBUG_TAG);
		break;
	case BOT_DEBUG_SEE_LEVEL:
		// Bot touches/finds waypoints
		snprintf(szDebugMsg, sizeof(szDebugMsg), "%s:SEE]=>", BOT_DEBUG_TAG);
		break;
	}

	BotMessage(pEntity, errorlevel, "%s%s", szDebugMsg, string);
}

void BotPrintTalkMessage(const char* fmt, ...)
{
	va_list argptr;
	static char string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	edict_t* pPlayer;

	for (int i = 0; i < MAX_PLAYERS; i++)
	{
		const CClient* pClient = gBotGlobals.m_Clients.GetClientByIndex(i);

		if (!pClient->IsUsed())
			continue;

		if ((pPlayer = pClient->GetPlayer()) == nullptr)
			continue;

		BotPrintTalkMessageOne(pPlayer, string);
	}
}

void BotPrintTalkMessageOne(edict_t* pClient, const char* fmt, ...)
{
	va_list argptr;
	static char string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	if (pClient == nullptr)
		return;

	if (pClient->v.flags & FL_FAKECLIENT)
		return;

	ClientPrint(pClient, HUD_PRINTTALK, string);
}

void BotFile_Write(const char* string)
{
	// Use std::unique_ptr with a custom deleter for FILE*
	auto fileDeleter = [](std::FILE* file) {
		if (file) {
			std::fclose(file);
		}
	};

	const std::unique_ptr<std::FILE, decltype(fileDeleter)> fp(std::fopen(BOT_CRASHLOG_FILE, "a"), fileDeleter);

	if (fp)
	{
		char time_str[512];
		const time_t ltime = std::time(nullptr);
		const tm* today = std::localtime(&ltime);

		std::strftime(time_str, sizeof(time_str), "%m/%d/%Y %H:%M:%S", today);
		std::fprintf(fp.get(), "%s => ", time_str);
		std::fprintf(fp.get(), "%s\n", string);
		// No need to explicitly call std::fclose; std::unique_ptr will handle it
	}
}

void BotMessage(edict_t* pEntity, const int errorlevel, const char* fmt, ...)
{
	va_list argptr;
	static char string[1024];

	va_start(argptr, fmt);
	vsnprintf(string, sizeof(string), fmt, argptr);
	va_end(argptr);

	if (pEntity != nullptr)
	{
		if (IS_DEDICATED_SERVER())
		{
			std::printf("%s%s Message : %s\n", BOT_DBG_MSG_TAG, STRING(pEntity->v.netname), string);
		}

		if (!gBotGlobals.m_bNetMessageStarted)
			// cant do a message at the moment
		{
			ClientPrint(pEntity, HUD_PRINTCONSOLE, BOT_DBG_MSG_TAG);
			ClientPrint(pEntity, HUD_PRINTCONSOLE, string);
			ClientPrint(pEntity, HUD_PRINTCONSOLE, "\n");
		}
		else
			ALERT(at_console, string);
	}
	else
	{
		if (errorlevel)
		{
			switch (errorlevel)
			{
			case 1:
			{
				UTIL_LogPrintf("!!!!ERROR : %s%s\n", BOT_DBG_MSG_TAG, string);

				ALERT(at_console, BOT_DBG_MSG_TAG);

				BotFile_Write(string);
				ALERT(at_error, string);

#ifndef __linux__
				MessageBox(nullptr, string, "RCBot Error", MB_OK);
#endif
				std::exit(0);
			}
			//break;
			case 2:
				UTIL_LogPrintf("!!!!ERROR : %s%s\n", BOT_DBG_MSG_TAG, string);

				ALERT(at_console, BOT_DBG_MSG_TAG);

				BotFile_Write(string);
				ALERT(at_error, string);

#ifndef __linux__
				MessageBox(nullptr, string, "RCBot Error", MB_OK);
#endif
				std::exit(0);

				//break;
			default:
				ALERT(at_console, "BotMessage() : errorlevel invalid\n");
			}
		}
		else
		{
			g_engfuncs.pfnServerPrint(BOT_DBG_MSG_TAG);
			g_engfuncs.pfnServerPrint(string);
			g_engfuncs.pfnServerPrint("\n");
			/*
			if ( IS_DEDICATED_SERVER() )
			{
			//	g_engfuncs.pfnServerPrint( string );
			std::printf("%s",BOT_DBG_MSG_TAG);
				std::printf("%s",string);
			}
			else
			{
				ALERT(at_console,BOT_DBG_MSG_TAG);
				ALERT(at_console,string);
			}				*/
		}

		/*if ( IS_DEDICATED_SERVER() )
			std::printf("\n");
		else
			ALERT(at_console,"\n");*/
	}
}

///////////////////////////////////////////////////////////////////////////
// BOT TASK EQUAL OPERATOR...
bool CBotTask::operator == (const CBotTask& Task) const
{
	return m_Task == Task.Task() &&
		m_iInfo == Task.TaskInt() &&
		m_fInfo == Task.TaskFloat() &&
		m_vInfo == Task.TaskVector() &&
		TaskEdict() == Task.TaskEdict();
}

bool EntityIsSelectable(const edict_t* pEdict)
// useful for bot commanders, if ever, they will know what they can select
{
	return pEdict->v.iuser4 & MASK_SELECTABLE;
}

bool EntityIsCommander(const edict_t* pEdict)
{
	return pEdict == gBotGlobals.GetCommander();
}

bool EntityIsWeldable(edict_t* pEntity)
// returns true if an entity can be welded using the welder in NS
{
	if (EntityIsBuildable(pEntity))
		return false; // gotta build it first
	if (EntityIsAlien(pEntity))
		return false;
	if (pEntity->v.iuser3 == AVH_USER3_WELD)
	{
		if (pEntity->v.fuser1 != -1000.0f && pEntity->v.fuser2 != 1000.0f)
			return true;
	}
	if (!EntityIsSelectable(pEntity))
		return false;
	if (EntityIsMarineStruct(pEntity) && pEntity->v.fuser2 < 1000.0f)
		return true;
	if (pEntity->v.iuser3 == AVH_USER3_MARINE_PLAYER)
	{
		if (EntityIsCommander(pEntity))
			return false;

		return pEntity->v.velocity.Length() < 1 && EntityIsAlive(pEntity) && pEntity->v.armorvalue < UTIL_NS_GetMaxArmour(pEntity);
	}

	if (std::strcmp("team_webstrand", STRING(pEntity->v.classname)) == 0)
		return true;

	return false;
}

void CBot::HearSound(const eSoundType iSound, const Vector& vOrigin, edict_t* pEdict)
// bot hears a type of sound
{
	CBotTask TaskToAdd = CBotTask(BOT_TASK_NONE);

	switch (iSound)
	{
	case SOUND_UNKNOWN:
		break;
	case SOUND_PLAYER_PAIN:
	{
		const CBotTask* currentTask = m_Tasks.CurrentTask();

		if (currentTask && currentTask->TaskEdict())
		{
			if (currentTask->TaskEdict() == pEdict)
				UpdateCondition(BOT_CONDITION_TASK_EDICT_PAIN);
		}
	}
	break;
	case SOUND_PLAYER:
		if (IsEnemy(pEdict) && !m_pEnemy)
		{
			// Dont hear stuff when trying to concentrate on the human tower :p
			if (!m_CurrentTask || m_CurrentTask->Task() != BOT_TASK_HUMAN_TOWER)
				TaskToAdd = CBotTask(BOT_TASK_LISTEN_TO_SOUND, m_Tasks.GetNewScheduleId(), nullptr, 0, 0, EntityOrigin(pEdict));
		}
		break;
	case SOUND_DOOR:
		// if ever, you can make the bot react to doors moving.
		break;
	case SOUND_WEAPON:
		break;
	case SOUND_FOLLOW:
	case SOUND_NEEDBACKUP:
		if (!m_stSquad && !IsEnemy(pEdict))
		{
			m_stSquad = gBotGlobals.m_Squads.AddSquadMember(pEdict, m_pEdict);
			if (m_stSquad)
				TaskToAdd = CBotTask(BOT_TASK_FOLLOW_LEADER, m_Tasks.GetNewScheduleId(), pEdict);
		}
		break;
	case SOUND_NEEDHEALTH:
	{
		if (pEdict && pEdict != m_pEdict && IsInVisibleList(pEdict))
		{
			if (!m_pEnemy && !m_Tasks.HasTask(CBotTask(BOT_TASK_HEAL_PLAYER, 0, pEdict)))
			{
				bool bCanHeal = false;

				if (gBotGlobals.IsNS())
				{
					bCanHeal = IsGorge() && HasWeapon(static_cast<int>(NSWeapon::HEALINGSPRAY));
				}
				/*else if (gBotGlobals.IsMod(MOD_SVENCOOP))
				{
					bCanHeal = HasWeapon(SVEN_WEAPON_MEDKIT);
				}
				else if (gBotGlobals.IsMod(MOD_TFC))
				{
					if (pev->playerclass == TFC_CLASS_MEDIC && HasWeapon(TF_WEAPON_MEDIKIT))
						bCanHeal = true;
					else if (pev->playerclass == TFC_CLASS_ENGINEER && HasWeapon(TF_WEAPON_SPANNER))
						bCanHeal = true;
				}*/

				if (bCanHeal)
				{
					const int iNewScheduleId = m_Tasks.GetNewScheduleId();

					AddPriorityTask(CBotTask(BOT_TASK_HEAL_PLAYER, iNewScheduleId, pEdict));
					AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pEdict));

					break;
				}
			}
		}
	}
	break;
	case SOUND_TAKE_COVER:
	{//moomoo2
		if (pEdict && pEdict != m_pEdict && IsInVisibleList(pEdict))
		{
			if (!m_Tasks.HasSchedule(BOT_SCHED_RUN_FOR_COVER))
			{
				RunForCover(vOrigin);
				break;
			}
		}
	}
	break;
	case SOUND_NEEDAMMO:
		break;
	case SOUND_COVERING:
		break;
	case SOUND_TAUNT:
		break;
	case SOUND_INPOSITION:
		break;
	case SOUND_INCOMING:
		if (!IsEnemy(pEdict))
		{
			if (gBotGlobals.m_iCurrentMod != MOD_NS || !IsGorge())
				TaskToAdd = CBotTask(BOT_TASK_FIND_PATH, m_Tasks.GetNewScheduleId(), pEdict);
		}
		//else
		//	TaskToAdd = CBotTask(BOT_TASK_LISTEN_TO_SOUND,pEdict,iSound,0,vOrigin);
		break;
	case SOUND_MOVEOUT:
		// NS player radio
		break;
	case SOUND_ALLCLEAR:
		// NS player radio
		break;
	case SOUND_HUD:
		break;
	case SOUND_BUTTON:
		// someone (or something!) pressed a button
		break;
	case SOUND_TURRETS:
		// turrets firing in NS
		break;
	case SOUND_MISC:
		break;
	case SOUND_ATTACK:
		// NS alien 'radio' message
		break;
	case SOUND_BUILDINGHERE:
		// NS alien 'radio' message
		break;
	}

	if (TaskToAdd.Task() != BOT_TASK_NONE)
		AddPriorityTask(TaskToAdd);
}

edict_t* BotFunc_FindNearestButton(const Vector& vOrigin, const entvars_t* pDoor, Vector* vFoundOrigin)
//
// finds the nearest button to the door pDoor
{
	float fNearest = 0.0f;
	//float fDist = 0.0f; // Not used? [APG]RoboCop[CL]

	edict_t* pBestTarget = nullptr;

	const char* szTargetname = const_cast<char*>(STRING(pDoor->targetname));

	TraceResult tr;

	// check the masters list first
	edict_t* pTarget = gBotGlobals.m_Masters.GetButtonForEntity(ENT(pDoor), vOrigin);

	if (pTarget)
		return pTarget;

	pTarget = nullptr;

	while ((pTarget = UTIL_FindEntityByString(pTarget, "target", szTargetname)) != nullptr)
	{
		Vector vEntityOrigin = EntityOrigin(pTarget);

		const float fDist = (vEntityOrigin - vOrigin).Length();

		if (pBestTarget == nullptr || fDist < fNearest)
		{
			// if it's svencoop, a lot of doors are opened by buttons through obstacles
			// so don't check if it is visible or not.
			if (pTarget->v.solid != SOLID_TRIGGER)
			{
				UTIL_TraceLine(vOrigin, vEntityOrigin, ignore_monsters, nullptr, &tr);

				if (tr.pHit == pTarget || tr.flFraction >= 1.0f)
				{
					pBestTarget = pTarget;
					//fNearest = fDist; // Not used? [APG]RoboCop[CL]

					if (vFoundOrigin)
						*vFoundOrigin = vEntityOrigin;

					break;
				}

				// try absmin/absmax for those tedious maps
				UTIL_TraceLine(vOrigin, vEntityOrigin + pTarget->v.size, ignore_monsters, nullptr, &tr);

				if (tr.pHit == pTarget || tr.flFraction >= 1.0f)
				{
					pBestTarget = pTarget;
					//fNearest = fDist; // Not used? [APG]RoboCop[CL]

					if (vFoundOrigin)
						*vFoundOrigin = vEntityOrigin + pTarget->v.size;

					break;
				}

				UTIL_TraceLine(vOrigin, vEntityOrigin - pTarget->v.size, ignore_monsters, nullptr, &tr);

				if (tr.pHit == pTarget || tr.flFraction >= 1.0f)
				{
					pBestTarget = pTarget;
					//fNearest = fDist; // Not used? [APG]RoboCop[CL]

					if (vFoundOrigin)
						*vFoundOrigin = vEntityOrigin - pTarget->v.size;

					break;
				}
			}
			else
			{
				pBestTarget = pTarget;
				fNearest = fDist;
			}
		}
	}

	if (pBestTarget)
	{
		// sometimes we might get things that are not buttons, like triggers
		if (!UTIL_IsButton(pBestTarget))
			return nullptr;
	}

	return pBestTarget;
}

bool CBot::SentryNeedsRepaired() const
{
	if (const CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(m_pEdict))
	{
		const edict_t* pSentry = pClient->getTFCSentry();

		if (pSentry == nullptr)
		{
			return false;
		}

		return pSentry->v.health < pSentry->v.max_health * 0.75f;
	}
	return false;
}

bool CBot::HasUpgraded(const int iUpgrade) const
{
	// returns true if this alien bot in NS has upgraded to a specific trait yet
	switch (iUpgrade)
	{
	case BOT_UPGRADE_DEF:
		return pev->iuser4 & MASK_UPGRADE_1 ||
			pev->iuser4 & MASK_UPGRADE_2 || // Needs a def upgrade?
			pev->iuser4 & MASK_UPGRADE_3;
	case BOT_UPGRADE_SEN:
		return pev->iuser4 & MASK_UPGRADE_4 || // Needs movement upgrade?
			pev->iuser4 & MASK_UPGRADE_5 ||
			pev->iuser4 & MASK_UPGRADE_6;
	case BOT_UPGRADE_MOV:
		return pev->iuser4 & MASK_UPGRADE_7 ||
			pev->iuser4 & MASK_UPGRADE_8 ||
			pev->iuser4 & MASK_UPGRADE_9;
	default:
		break;
	}

	return false;
}

void CBot::DuckAndJump()
// Makes bot duck first and then jump
// if the bot has a long jump module
// then it will do a long jump.
{
	m_fStartJumpTime = gpGlobals->time + 0.1f;
	m_fEndJumpTime = gpGlobals->time + 0.2f;

	m_fStartDuckTime = gpGlobals->time;
	m_fEndDuckTime = gpGlobals->time + 0.2f;
}

void CBot::JumpAndDuck()
// makes bot jump and crouch to jump a bit
// higher
{
	if (m_fEndJumpTime < gpGlobals->time)
	{
		/*if (gBotGlobals.IsMod(MOD_SVENCOOP))
		{
			if (m_pCurrentWeapon && m_pCurrentWeapon->GetID() == SVEN_WEAPON_MINIGUN)
				FakeClientCommand(m_pEdict, "drop");
		}*/

		m_fStartJumpTime = gpGlobals->time;
		m_fEndJumpTime = gpGlobals->time + 0.1f;
	}
	if (m_fEndDuckTime < gpGlobals->time)
	{
		m_fStartDuckTime = gpGlobals->time + 0.1f;
		m_fEndDuckTime = gpGlobals->time + 0.7f;
	}
}

// NATURAL SELECTION
//------------------------
// HasVisitedResourceTower
// AddVisitedResourceTower.
bool CBot::HasVisitedResourceTower(const edict_t* pEdict) const
{
	const int iMax = m_iVisitedFuncResources;

	for (int i = 0; i < iMax; i++)
	{
		if (m_pVisitedFuncResources[i] == pEdict)
			return true;
	}

	return false;
}

// Make gorges hold an array of resource fountains/towers theyve already visited
// so they know not to visit them again for a while.
void CBot::AddVisitedResourceTower(edict_t* pEdict)
{
	// Check if the resource tower is already visited
	for (int i = 0; i < m_iVisitedFuncResources; i++)
	{
		if (m_pVisitedFuncResources[i] == pEdict)
		{
			return; // Already visited
		}
	}

	// Ensure we don't exceed the maximum allowed positions
	if (m_iVisitedFuncResources < MAX_REMEMBER_POSITIONS)
	{
		m_pVisitedFuncResources[m_iVisitedFuncResources++] = pEdict;
	}
	else
	{
		// Handle the case where the array is full (optional logic)
		// Example: Replace a random entry (if needed)
		const int randomIndex = RANDOM_LONG(0, MAX_REMEMBER_POSITIONS - 1);
		m_pVisitedFuncResources[randomIndex] = pEdict;
	}
}

// Remember Position of enemy or something else important
void CBot::RememberPosition(const Vector& vOrigin, edict_t* pEntity, const int flags)
{
	m_vRememberedPositions.addPosition(vOrigin, pEntity, flags, pev->origin);
}

void CBot::AddTask(const CBotTask& Task)
{
	m_Tasks.AddTaskToEnd(Task);
}

void CBot::AddPriorityTask(const CBotTask& Task)
{
	m_Tasks.RemovePaths();
	m_Tasks.AddTaskToFront(Task);
}

void CBot::StopMoving()
{
	m_bMoveToIsValid = false;
}

void CBot::SetMoveVector(const Vector& vOrigin)
{
	m_vMoveToVector = vOrigin;
	m_bMoveToIsValid = true;
}

// Get proper Id value for weapon, DMC mucks things up
int BotFunc_GetBitSetOf(const int iId)
{
	int weapon_index = 0;
	int value = iId;

	while (value)
	{
		weapon_index++;
		value = value >> 1;
	}

	return weapon_index;
}

bool CBot::HasWeapon(const int iWeapon) const
{
	//	if ( gBotGlobals.IsMod(MOD_DMC) )
	//		return ((m_iBotWeapons) & (1<<(iWeapon-1))) != 0;

	return (m_iBotWeapons & 1 << iWeapon) != 0;
}

// Change a leader of a squad, this can cause lots of effects
void CBotSquads::ChangeLeader(CBotSquad* theSquad)
{
	// first change leader to next squad member
	theSquad->ChangeLeader();

	// if no leader anymore/no members in group
	if (theSquad->IsLeader(nullptr))
	{
		// make sure any bots who has this squad set
		// has their squad removed/cleared.
		for (CBot& m_Bot : gBotGlobals.m_Bots)
		{
			CBot* pBot = &m_Bot;

			if (pBot->InSquad(theSquad))
			{
				pBot->ClearSquad();
			}
		}

		// must also remove from stack of available squads.
		m_theSquads.Remove(theSquad);
	}
}

Vector CBotSquad::GetFormationVector(edict_t* pEdict) const
{
	Vector vBase = Vector(0, 0, 0);
	// vBase = first : offset from leader origin without taking into consideration spread and position

	edict_t* pLeader = GetLeader();

	const int iPosition = GetFormationPosition(pEdict);
	const Vector vLeaderOrigin = EntityOrigin(pLeader);

	const int iMod = iPosition % 2;

	UTIL_MakeVectors(m_vLeaderAngle); // leader body angles as base

	// going to have members on either side.
	switch (m_theDesiredFormation)
	{
	case SQUAD_FORM_NONE://TODO: Checked if it functions [APG]RoboCop[CL]
	{
		break;
	}
	case SQUAD_FORM_VEE:
	{
		if (iMod)
			vBase = gpGlobals->v_forward - gpGlobals->v_right;
		else
			vBase = gpGlobals->v_forward + gpGlobals->v_right;
	}
	break;
	case SQUAD_FORM_WEDGE:
	{
		if (iMod)
			vBase = -(gpGlobals->v_forward - gpGlobals->v_right);
		else
			vBase = -(gpGlobals->v_forward + gpGlobals->v_right);
	}
	break;
	case SQUAD_FORM_LINE:
	{
		// have members on either side of leader

		if (iMod)
			vBase = gpGlobals->v_right;
		else
			vBase = -gpGlobals->v_right;
	}
	break;
	case SQUAD_FORM_COLUMN:
	{
		vBase = -gpGlobals->v_forward;
	}
	break;
	case SQUAD_FORM_ECH_LEFT:
	{
		vBase = -gpGlobals->v_forward - gpGlobals->v_right;
	}
	break;
	case SQUAD_FORM_ECH_RIGHT:
	{
		vBase = -gpGlobals->v_forward + gpGlobals->v_right;
	}
	break;
	}

	vBase = vBase * m_fDesiredSpread * static_cast<float>(iPosition);

	TraceResult tr;

	UTIL_TraceLine(vLeaderOrigin, vLeaderOrigin + vBase, ignore_monsters, dont_ignore_glass, pLeader, &tr);

	vBase = tr.vecEndPos;

	if (tr.flFraction < 1.0f)
	{
		const float fDist = vBase.Length();
		vBase = vBase.Normalize();

		vBase = vBase * (fDist - 32);
	}

	return vBase;
}

// AddSquadMember can have many effects
// 1. scenario: squad leader exists as squad leader
//              assign bot to squad
// 2. scenario: 'squad leader' exists as squad member in another squad
//              assign bot to 'squad leaders' squad
// 3. scenario: no squad has 'squad leader'
//              make a new squad
CBotSquad* CBotSquads::AddSquadMember(edict_t* pLeader, edict_t* pMember)
{
	dataStack<CBotSquad*> tempStack = m_theSquads;
	CBotSquad* theSquad;
	CBot* pBot;

	char msg[120];

	if (!pLeader)
		return nullptr;

	if (UTIL_GetTeam(pLeader) != UTIL_GetTeam(pMember))
		return nullptr;

	if (CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(pLeader))
	{
		pClient->AddNewToolTip(BOT_TOOL_TIP_SQUAD_HELP);
	}

	snprintf(msg, sizeof(msg), "%s %s has joined your squad", BOT_DBG_MSG_TAG, STRING(pMember->v.netname));
	ClientPrint(pLeader, HUD_PRINTTALK, msg);

	while (!tempStack.IsEmpty())
	{
		theSquad = tempStack.ChooseFromStack();

		// if leader or member...
		if (theSquad->IsLeader(pLeader) || theSquad->IsMember(pLeader)) {
			theSquad->AddMember(pMember);
			tempStack.Init();
			return theSquad;
		}
	}

	// no squad with leader, make one

	theSquad = new CBotSquad(pLeader, pMember);

	m_theSquads.Push(theSquad);

	if ((pBot = UTIL_GetBotPointer(pLeader)) != nullptr)
	{
		pBot->SetSquad(theSquad);
	}

	return theSquad;
}

void CBot::AddToSquad(edict_t* pLeader)
{
	m_stSquad = gBotGlobals.m_Squads.AddSquadMember(pLeader, m_pEdict);
	if (m_stSquad)
		AddPriorityTask(CBotTask(BOT_TASK_FOLLOW_LEADER, m_Tasks.GetNewScheduleId(), pLeader));
}

bool CBot::CanAddToSquad(edict_t* pLeader)
{
	return !m_stSquad && !IsEnemy(pLeader) && GetTeam() == UTIL_GetTeam(pLeader);
}

void CBotSquads::RemoveSquad(CBotSquad* pSquad)
{
	for (CBot& m_Bot : gBotGlobals.m_Bots)
	{
		CBot* pBot = &m_Bot;

		if (pBot->InSquad(pSquad))
			pBot->ClearSquad();
	}

	m_theSquads.Remove(pSquad);

	//	if (pSquad != NULL)
	delete pSquad;
}

bool CBot::RemoveMySquad()
// return true if a squad was removed
{
	if (!m_stSquad)
		return false;

	if (m_stSquad->IsLeader(m_pEdict))
	{
		gBotGlobals.m_Squads.RemoveSquad(m_stSquad);
		m_stSquad = nullptr;
		return true;
	}

	return false;
}

//TODO: Maybe need to be revised [APG]RoboCop[CL]
void CBot::FaceLadderWall() const
{
	TraceResult tr;
	Vector v_src = pev->origin + pev->view_ofs;

	float f_min_dist = -1.0f;
	constexpr float EPSILON = 1e-6f; // Small tolerance value

	Vector v_best_plane_normal;

	for (int i = 0; i < 4; ++i)
	{
		constexpr float TRACE_DISTANCE = 32.0f;
		Vector v_dir;

		switch (i)
		{
		case 0: v_dir = gpGlobals->v_forward; break; // Forward
		case 1: v_dir = -gpGlobals->v_forward; break; // Backward
		case 2: v_dir = gpGlobals->v_right; break; // Right
		case 3: v_dir = -gpGlobals->v_right; break; // Left
		}
		Vector v_dest = v_src + v_dir * TRACE_DISTANCE;
		UTIL_TraceLine(v_src, v_dest, dont_ignore_monsters, pev->pContainingEntity, &tr);

		if (tr.flFraction < 1.0f && tr.pHit && std::strcmp("func_wall", STRING(tr.pHit->v.classname)) == 0)
		{
			const float f_dist = (tr.vecEndPos - v_src).Length();
			if (std::fabs(f_min_dist - (-1.0f)) < EPSILON || f_dist < f_min_dist)
			{
				f_min_dist = f_dist;
				v_best_plane_normal = tr.vecPlaneNormal;
			}
		}
	}

	if (std::fabs(f_min_dist - (-1.0f)) > EPSILON) // Use std::fabs for absolute difference
	{
		constexpr float FLIP_ANGLE = 180.0f;

		Vector view_angles = UTIL_VecToAngles(v_best_plane_normal);
		view_angles.y += FLIP_ANGLE; // Flip to face the wall
		pev->ideal_yaw = view_angles.y;
		UTIL_FixFloatAngle(&pev->ideal_yaw);
	}
	else
	{
		// If no wall is found, maintain the current yaw to prevent spinning.
		pev->ideal_yaw = pev->v_angle.y;
		UTIL_FixFloatAngle(&pev->ideal_yaw);
	}
}

void CBot::BotOnLadder()
{
	// check if the bot has JUST touched this ladder...
	if (m_siLadderDir == LADDER_UNKNOWN)
	{
		// Square up to the nearest wall.
		FaceLadderWall();
	}

	// moves the bot up or down a ladder.  if the bot can't move
	// (i.e. get's stuck with someone else on ladder), the bot will
	// change directions and go the other way on the ladder.

	if (m_siLadderDir == LADDER_UP)  // is the bot currently going up?
	{
		pev->v_angle.x = -80.0f;  // look upwards

		//TODO: to replace 'moved_distance' and 'prev_speed' [APG]RoboCop[CL]
		// check if the bot hasn't moved much since the last location...
		//if (moved_distance <= 1 && prev_speed >= 1.0f)
		//{
			//// the bot must be stuck, change directions...
			//
			//pev->v_angle.x = 80.0f;  // look downwards
			//m_siLadderDir = LADDER_DOWN;
		//}
	}
	else if (m_siLadderDir == LADDER_DOWN)  // is the bot currently going down?
	{
		pev->v_angle.x = 80.0f;  // look downwards

		// check if the bot hasn't moved much since the last location...
		//if (moved_distance <= 1 && prev_speed >= 1.0f)
		//{
			//// the bot must be stuck, change directions...
			//
			//pev->v_angle.x = -80;  // look upwards
			//m_siLadderDir = LADDER_UP;
		//}
	}
	else  // the bot hasn't picked a direction yet, try going up...
	{
		pev->v_angle.x = -80.0f;  // look upwards
		m_siLadderDir = LADDER_UP;
	}

	// move forward (i.e. in the direction the bot is looking, up or down)
	pev->button |= IN_FORWARD;
}

eMasterType CMasterEntity::CanFire(edict_t* pActivator) const
{
	if (edict_t* pMaster = FIND_ENTITY_BY_TARGETNAME(nullptr, m_szMasterName))
	{
		if (CBaseEntity* pentMaster = static_cast<CBaseEntity*>(GET_PRIVATE(pMaster)))
		{
			if (CBaseEntity* pentActivator = static_cast<CBaseEntity*>(GET_PRIVATE(pActivator)))
			{
				if (!pentMaster->IsTriggered(pentActivator))
					return MASTER_NOT_TRIGGERED;

				return MASTER_TRIGGERED;
			}
		}
	}

	return MASTER_FAULT;
}

bool CBot::WantToFollowEnemy(const edict_t* pEnemy) const
// return true if bot wants to follow an enemy once out of sight
// might want to add a few more things to it though
{
	// a bot running the uplink or a flag to its mark follows no enemy (CHANGE 11); one under the commander's order not past its
	// leash, and a holder none (CHANGE 30)
	if (ObjCarrierRuns() || !CmdMayChase(m_pEdict, pEnemy))
		return false;

	std::vector<ga_value> weights;

	/*if (gBotGlobals.IsMod(MOD_TFC))
	{
		if (m_pFlag != NULL)
			return false;
		else if (gBotGlobals.TFC_playerHasFlag(pEnemy))
			return true;
		else if (m_vGoalOrigin.IsVectorSet())
		{
			return (m_vGoalOrigin.GetVector() - EntityOrigin(pEnemy)).Length() < DistanceFrom(m_vGoalOrigin.GetVector());
		}
		else if (pev->playerclass == TFC_CLASS_SCOUT)
			return false;
	}*/

	weights.emplace_back(m_GASurvival->get(12));
	weights.emplace_back(m_GASurvival->get(13));
	weights.emplace_back(m_GASurvival->get(14));
	weights.emplace_back(m_GASurvival->get(15));

	std::vector<ga_value> inputs;

	dec_followEnemy->setWeights(weights);

	if (pEnemy == nullptr)
		return false;

	inputs.emplace_back(pev->health / pev->max_health);
	inputs.emplace_back(DistanceFromEdict(pEnemy) * 0.001f);
	inputs.emplace_back(pev->size.Length() / pEnemy->v.size.Length());

	dec_followEnemy->input(inputs);
	dec_followEnemy->execute();

	weights.clear();
	inputs.clear();

	//return dec_followEnemy->fired(); //Not required? [APG]RoboCop[CL]

	switch (gBotGlobals.m_iCurrentMod)
	{
	case MOD_NS:
		// always follow enemy in NS except gorge
		if (IsGorge())
			return false;

		return true;
		//break;
		/*case MOD_TFC:
		// focus on capturing the flag only
		if ( m_bHasFlag )
			return false;
			break;*/
	case MOD_DMC:
		if (DMC_HasInvisibility() || DMC_HasInvulnerability())
			return true;
		break;
		/*case MOD_SVENCOOP:
		{
			float fEnemySize;

			// Got 'lots' of health then Yes
			if ( pev->health > (pev->max_health * 0.3) )
				return true;

			fEnemySize = pEnemy->v.size.Length();

			// Enemy a lot smaller than me? !!
			if ( fEnemySize <= (pev->size.Length()*0.75) )
				return true; // yeah why not try to finish it off

			return false;
			}*/
	}

	return pev->health > pev->max_health * 0.3f;
}

edict_t* CMasterEntity::FindButton(const Vector& vOrigin) const
{
	edict_t* pButton = nullptr;
	const edict_t* pStart = nullptr;

	//edict_t *pBestButton = NULL;

	edict_t* pNearestVis = nullptr;
	edict_t* pNearest = nullptr;

	float fNearestVisDist = 0.0f;
	float fNearestDist = 0.0f;

	TraceResult tr;

	while ((pButton = FIND_ENTITY_BY_TARGET(pButton, m_szMasterName)) != nullptr)
	{
		if (pStart == nullptr)
			pStart = pButton;
		else if (pButton == pStart)
			break; // finished

		Vector vButtonOrigin = EntityOrigin(pButton);

		float fDist = (vOrigin - vButtonOrigin).Length();

		if (UTIL_IsButton(pButton))
		{
			UTIL_TraceLine(vOrigin, vButtonOrigin, ignore_monsters, dont_ignore_glass, nullptr, &tr);

			if (tr.flFraction >= 1.0f)
			{
				if (!pNearestVis || fDist < fNearestVisDist)
				{
					fNearestVisDist = fDist;
					pNearestVis = pButton;
				}
			}
			else
			{
				if (!pNearest || fDist < fNearestDist)
				{
					fNearestDist = fDist;
					pNearest = pButton;
				}
			}
		}
		else
		{
			const char* szRelayName = const_cast<char*>(STRING(pButton->v.targetname));

			edict_t* pButton2;
			const edict_t* pStart2 = nullptr;

			while ((pButton2 = FIND_ENTITY_BY_TARGET(pButton, szRelayName)) != nullptr)
			{
				if (pStart2 == nullptr)
					pStart2 = pButton2;
				else if (pButton2 == pStart2)
					break;// finished

				vButtonOrigin = EntityOrigin(pButton2);

				fDist = (vOrigin - vButtonOrigin).Length();

				if (UTIL_IsButton(pButton2))
				{
					UTIL_TraceLine(vOrigin, vButtonOrigin, ignore_monsters, dont_ignore_glass, nullptr, &tr);

					if (tr.flFraction >= 1.0f)
					{
						if (!pNearestVis || fDist < fNearestVisDist)
						{
							fNearestVisDist = fDist;
							pNearestVis = pButton2;
						}
					}
					else
					{
						if (!pNearest || fDist < fNearestDist)
						{
							fNearestDist = fDist;
							pNearest = pButton2;
						}
					}
				}
			}
		}
	}

	if (pNearestVis)
		return pNearestVis;

	return pNearest;
}

edict_t* CBot::PlayerStandingOnMe() const
{
	for (int i = 1; i <= gpGlobals->maxClients; i++)
	{
		edict_t* pPlayer = INDEXENT(i);

		if (pPlayer == nullptr)
			continue;

		if (!*STRING(pPlayer->v.netname))
			continue;

		if (pPlayer->v.groundentity == m_pEdict)
			return pPlayer;
	}

	return nullptr;
}

edict_t* CBot::StandingOnPlayer() const
{
	if (edict_t* pStandingOn = pev->groundentity)
	{
		if (pStandingOn->v.flags & FL_CLIENT)
			return pStandingOn;
	}

	return nullptr;
}

void BotFunc_MakeSquad(CClient* pClient)
// Make a squad onto client
{
	edict_t* pEntity = pClient->GetPlayer();

	if (pEntity == nullptr)
		return;

	for (CBot& m_Bot : gBotGlobals.m_Bots)
	{
		CBot* pBot = &m_Bot;

		if (!pBot || !pBot->IsUsed())
			continue;
		if (pBot->DistanceFromEdict(pEntity) > 512)
			continue;

		if (pBot->CanAddToSquad(pEntity))
		{
			pBot->AddToSquad(pEntity);
		}
	}
}

void CBotSquad::ReturnAllToFormation()
{
	dataStack<MyEHandle> tempStack = this->m_theSquad;

	while (!tempStack.IsEmpty())
	{
		const edict_t* pMember = tempStack.ChooseFromStack().Get();

		if (pMember->v.flags & FL_FAKECLIENT)
		{
			if (CBot* pBot = UTIL_GetBotPointer(pMember))
			{
				pBot->m_Tasks.FlushTasks();
				pBot->AddPriorityTask(CBotTask(BOT_TASK_FOLLOW_LEADER, pBot->m_Tasks.GetNewScheduleId()));
				pBot->SetSquad(this);
			}
		}
	}
}

bool BotFunc_BreakableIsEnemy(const edict_t* pBreakable, const edict_t* pEdict)
{
	const entvars_t* pEnemypev = &pBreakable->v;
	// i. explosives required to blow breakable
	// ii. OR is not a world brush (non breakable) and can be broken by shooting
	if (!(pEnemypev->flags & FL_WORLDBRUSH) && !(pEnemypev->spawnflags & SF_BREAK_TRIGGER_ONLY))
	{
		const Vector* vSize = &pEnemypev->size;
		const Vector* vMySize = &pEdict->v.size;

		if (*STRING(pEnemypev->target) ||
			vSize->x >= vMySize->x ||
			vSize->y >= vMySize->y ||
			vSize->z >= vMySize->z / 2)
		{
			// Only shoot breakables that are bigger than me (crouch size)
			// or that target something...
			return pEnemypev->health < 1000 && !(pEnemypev->effects & EF_NODRAW); // breakable still visible (not broken yet)
		}
	}

	return false;
}

edict_t* BotFunc_FindRandomEntity(const char* szClassname)
// find a random entity with classname
{
	dataUnconstArray<edict_t*> theEntities;

	edict_t* pEntity = nullptr;

	while ((pEntity = UTIL_FindEntityByClassname(pEntity, szClassname)) != nullptr)
	{
		theEntities.Add(pEntity);
	}

	if (theEntities.IsEmpty())
		return nullptr;

	pEntity = theEntities.Random();

	theEntities.Clear();

	return pEntity;
}

bool BotFunc_GetStructuresToBuildForEntity(const AvHUser3 iBuildingType, int* iDefs, int* iOffs, int* iSens, int* iMovs)
{
	const CThingToBuild* theThingsToBuild = nullptr;

	switch (iBuildingType)
	{
	case AVH_USER3_HIVE:
		// lets say put a couple of offenses
		// def chambers first etc.
		theThingsToBuild = &gBotGlobals.m_ThingsToBuild->m_forHive;
		break;
	case AVH_USER3_ALIENRESTOWER:
		theThingsToBuild = &gBotGlobals.m_ThingsToBuild->m_forResTower;
		break;
	case AVH_USER3_OFFENSE_CHAMBER:
		theThingsToBuild = &gBotGlobals.m_ThingsToBuild->m_forOffenseChamber;
		break;
	case AVH_USER3_DEFENSE_CHAMBER:
		theThingsToBuild = &gBotGlobals.m_ThingsToBuild->m_forDefenseChamber;
		break;
	case AVH_USER3_MOVEMENT_CHAMBER:
		theThingsToBuild = &gBotGlobals.m_ThingsToBuild->m_forMovementChamber;
		break;
	case AVH_USER3_SENSORY_CHAMBER:
		theThingsToBuild = &gBotGlobals.m_ThingsToBuild->m_forSensoryChamber;
		break;
	default:
		break;
	}

	if (theThingsToBuild)
		theThingsToBuild->GetThingsToBuild(iOffs, iDefs, iMovs, iSens);

	return *iOffs || *iDefs || *iSens || *iMovs;
}

void CBot::FlapWings()
{
	Jump();

	if (m_fEndJumpTime + m_pFlyGAVals->get(0) < gpGlobals->time)
	{
		m_fStartJumpTime = 0.0f;
		m_fEndJumpTime = gpGlobals->time + m_pFlyGAVals->get(1);
	}
}

int BotFunc_GetStructureForGorgeBuild(const entvars_t* pGorge, entvars_t* pEntitypev)
// look for things that a gorge might want to build nearby the pEntitypev Entity.
{
	int iDefs = 0;
	int iOffs = 0;
	int iMovs = 0;
	int iSens = 0;

	const AvHUser3 iBuildingType = static_cast<AvHUser3>(pEntitypev->iuser3);

	const Vector vOrigin = pEntitypev->origin;

	// 2d distance
	const float fRange = (vOrigin - pGorge->origin).Length2D();

	// dont build out too far
	if (fRange > MAX_BUILD_RANGE)
		return 0;

	const bool bCanBuildNearby = BotFunc_GetStructuresToBuildForEntity(iBuildingType, &iDefs, &iOffs, &iSens, &iMovs);

	if (bCanBuildNearby)
	{
		if (pEntitypev->iuser3 == AVH_USER3_HIVE && UTIL_CanBuildHive(pEntitypev))
		{
			// unbuilt hive
			// build half of the stuff only so we can build the hive quicker
			iDefs = iDefs / 2;
			iOffs = iOffs / 2;
			iMovs = iMovs / 2;
			iSens = iSens / 2;
		}
		// get the buildings we still need to build
		UTIL_CountBuildingsInRange(pGorge->origin, fRange, &iDefs, &iOffs, &iSens, &iMovs);

		dataUnconstArray<int> iThingsToBuild;

		// got to build offense chambers?
		if (iOffs > 0)// can always build offense chambers
		{
			while (iOffs > 0)
			{
				iThingsToBuild.Add(ALIEN_BUILD_OFFENSE_CHAMBER);
				iOffs--;
			}
		}
		if (gBotGlobals.m_bHasDefTech && iDefs > 0)
		{
			while (iDefs > 0)
			{
				iThingsToBuild.Add(ALIEN_BUILD_DEFENSE_CHAMBER);
				iDefs--;
			}
		}
		if (gBotGlobals.m_bHasMovTech && iMovs > 0)
		{
			while (iMovs > 0)
			{
				iThingsToBuild.Add(ALIEN_BUILD_MOVEMENT_CHAMBER);
				iMovs--;
			}
		}
		if (gBotGlobals.m_bHasSensTech && iSens > 0)
		{
			while (iSens > 0)
			{
				iThingsToBuild.Add(ALIEN_BUILD_SENSORY_CHAMBER);
				iSens--;
			}
		}

		if (!iThingsToBuild.IsEmpty())
		{
			const int iToBuild = iThingsToBuild.Random();

			iThingsToBuild.Clear();

			return iToBuild;
		}
	}

	return 0;
}

void CBot::SayInPosition()
{
	if (!m_bSaidInPosition && m_fNextUseSayMessage < gpGlobals->time)
	{
		switch (gBotGlobals.m_iCurrentMod)
		{
		case MOD_NS:
			Impulse(SAYING_6);
			break;
		default:
			FakeClientCommand(m_pEdict, "say_team \"In Position!\"");
			break;
		}

		m_bSaidInPosition = true;
		m_fNextUseSayMessage = gpGlobals->time + 5.0f;
	}
}

/*bool CBot::IsHoldingMiniGun()
{
	return gBotGlobals.IsMod(MOD_SVENCOOP) && m_pCurrentWeapon && m_pCurrentWeapon->GetID() == SVEN_WEAPON_MINIGUN;
}*/

void CBot::RunForCover(const Vector& vOrigin, const bool bDoItNow, int iScheduleId)
{
	const bool bCovering = m_Tasks.HasSchedule(BOT_SCHED_RUN_FOR_COVER);

	if (bDoItNow || !bCovering)
	{
		// already got a cover chedule but want to override the old one
		if (bCovering) // remove it
			m_Tasks.FinishSchedule(BOT_SCHED_RUN_FOR_COVER);

		if (!iScheduleId)
			iScheduleId = m_Tasks.GetNewScheduleId();

		int iCoverWpt = WaypointLocations.GetCoverWaypoint(pev->origin, vOrigin, &m_FailedGoals);

		bool bReloading = false;

		// always try to crouch

		// ----------------------.....task......,.....ID....,..edict..,.int.,.........float .......
		AddPriorityTask(CBotTask(BOT_TASK_CROUCH, iScheduleId, nullptr, 0, RANDOM_FLOAT(1.0f, 2.0f)));

		if (iCoverWpt == -1)
		{
			// no cover point

			// use lowest cost techniques
			iCoverWpt = WaypointLocations.NearestWaypoint(m_vLowestEnemyCostVec, 320.0f, -1);

			// not found
			if (iCoverWpt == -1)
				return;
		}

		// Reload at the cover point in battlegrounds (slows you down)
		if (gBotGlobals.IsMod(MOD_BG))
		{
			//                                                        int = 1, "Don't wait for reload to complete"
			AddPriorityTask(CBotTask(BOT_TASK_RELOAD, iScheduleId, nullptr, 1));
			bReloading = true;
		}

		// cover waypoint valid and not already heading to this waypoint...?
		if (m_iWaypointGoalIndex != iCoverWpt)
		{
			if (gBotGlobals.IsDebugLevelOn(BOT_DEBUG_NAV_LEVEL) && gBotGlobals.m_pListenServerEdict)
				WaypointDrawBeam(gBotGlobals.m_pListenServerEdict, pev->origin, WaypointOrigin(iCoverWpt), 16, 5, 255, 0, 0, 127, 10);

			AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iScheduleId, nullptr, iCoverWpt, -2));
		}

		// reload NOW (if not battlegrounds)
		if (!bReloading)
		{
			if (m_pCurrentWeapon && m_pCurrentWeapon->NeedToReload())
			{
				//                                                        int = 1, "Don't wait for reload to complete"
				AddPriorityTask(CBotTask(BOT_TASK_RELOAD, iScheduleId, nullptr, 1));
			}
		}

		m_Tasks.GiveSchedIdDescription(iScheduleId, BOT_SCHED_RUN_FOR_COVER);
		// 7.5 seconds avg to run for cover
		m_Tasks.SetTimeToCompleteSchedule(iScheduleId, RANDOM_FLOAT(5.0f, 10.0f));
	}
}

///-------- NS Stuff -----------
bool CBot::IsInReadyRoom() const { return gBotGlobals.IsNS() && GetTeam() == TEAM_NONE; }
bool CBot::IsCommander() const { return gBotGlobals.IsNS() && EntityIsCommander(m_pEdict); }
bool CBot::IsMarine() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_MARINE_PLAYER; }
bool CBot::IsGestating() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_ALIEN_EMBRYO; }
bool CBot::IsAlien() const { return gBotGlobals.IsNS() && GetTeam() == TEAM_ALIEN; }
bool CBot::IsSkulk() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_ALIEN_PLAYER1; }
bool CBot::IsGorge() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_ALIEN_PLAYER2; }
bool CBot::IsLerk() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_ALIEN_PLAYER3; }
bool CBot::IsFade() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_ALIEN_PLAYER4; }
bool CBot::IsOnos() const { return gBotGlobals.IsNS() && pev->iuser3 == AVH_USER3_ALIEN_PLAYER5; }

/*void CBot::NeedMetal(const bool flush, const bool priority, const int iSched)
{
	if (flush)
		m_Tasks.FlushTasks();

	UpdateCondition(BOT_CONDITION_TASKS_CORRUPTED);

	m_fNextBuildTime = gpGlobals->time + 2.0f;

	edict_t* pAmmo = gBotGlobals.findBackpack(pev->origin, pev->team, 0, 50, 0, 0);

	int sched = iSched;

	if (iSched == 0)
		sched = m_Tasks.GetNewScheduleId();

	if (priority)
	{
		AddPriorityTask(CBotTask(BOT_TASK_PICKUP_ITEM, sched, pAmmo));
		AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, sched, pAmmo));
	}
	else
	{
		AddTask(CBotTask(BOT_TASK_FIND_PATH, sched, pAmmo));
		AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, sched, pAmmo));
	}

	//Find ammo
}

void CBot::FindBackPack(const int health, const int cells, const int armour, const int ammo, const bool flush,
	const bool priority, const int iSched)
{
	if (flush)
		m_Tasks.FlushTasks();

	UpdateCondition(BOT_CONDITION_TASKS_CORRUPTED);

	m_fNextBuildTime = gpGlobals->time + 2.0f;

	edict_t* pAmmo = gBotGlobals.findBackpack(pev->origin, pev->team, health, cells, armour, ammo);

	int sched = iSched;

	if (iSched == 0)
		sched = m_Tasks.GetNewScheduleId();

	if (priority)
	{
		AddPriorityTask(CBotTask(BOT_TASK_PICKUP_ITEM, sched, pAmmo));
		AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, sched, pAmmo));
	}
	else
	{
		AddTask(CBotTask(BOT_TASK_FIND_PATH, sched, pAmmo));
		AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, sched, pAmmo));
	}

	//Find ammo
}

///
// Repair bots sentry, given a schedule id for tasks
void CBot::RepairSentry(int iNewScheduleId)
{
	// get number of cells
	CBotWeapon* pSpanner = m_Weapons.GetWeapon(TF_WEAPON_SPANNER);
	int cells;

	if (pSpanner && (cells = pSpanner->PrimaryAmmo()) < 130)
	{
		//Vector location, int team, int min_health, int min_cells, int min_armor, int min_ammo )

		edict_t* pAmmopack = gBotGlobals.findBackpack(pev->origin, pev->team, 0, 50, 0, 0);

		if (pAmmopack)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, pAmmopack));
			AddTask(CBotTask(BOT_TASK_PICKUP_ITEM, iNewScheduleId, pAmmopack));
		}
	}
	else
	{
		edict_t* sentry = getSentry();

		if ( sentry == NULL )
		{
			char *classname[1] = {"building_sentrygun"};

			// get nearest sentry
			sentry = UTIL_FindNearestEntity(classname,1,m_vSentry,200.0f,false);
		}

		if (sentry)
		{
			AddTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, sentry));
			AddTask(CBotTask(BOT_TASK_TFC_REPAIR_BUILDABLE, iNewScheduleId, sentry));
		}
	}
}*/

edict_t* CBot::getSentry() const
{
	if (const CClient* pClient = gBotGlobals.m_Clients.GetClientByEdict(m_pEdict))
		return pClient->getTFCSentry();

	return nullptr;
}

/*bool CBot::ThinkSpyOnTeam(edict_t* pSpy)
{
	if (pSpy->v.team == pev->team)
		return true;

	if (pSpy == m_pSpySpotted)
	{
		// been away too long
		if (m_fSeeSpyTime < gpGlobals->time)
		{
			m_pSpySpotted = nullptr;
		}
		else
			return false;
	}

	// BOTMAN...
	// check if spy is disguised as my team...
	char* infobuffer;
	char color[32];
	int color_bot, color_player;

	infobuffer = (*g_engfuncs.pfnGetInfoKeyBuffer)(m_pEdict);
	std::strcpy(color, g_engfuncs.pfnInfoKeyValue(infobuffer, "topcolor"));
	std::sscanf(color, "%d", &color_bot);

	infobuffer = (*g_engfuncs.pfnGetInfoKeyBuffer)(pSpy);
	std::strcpy(color, g_engfuncs.pfnInfoKeyValue(infobuffer, "topcolor"));
	std::sscanf(color, "%d", &color_player);

	if ((color_bot == 140 || color_bot == 148 || color_bot == 150 || color_bot == 153) &&
		(color_player == 140 || color_player == 148 || color_player == 150 || color_player == 153))
		return true;

	if ((color_bot == 5 || color_bot == 250 || color_bot == 255) &&
		(color_player == 5 || color_player == 250 || color_player == 255))
		return true;

	if (color_bot == 45 && color_player == 45)
		return true;

	if ((color_bot == 80 || color_bot == 100) &&
		(color_player == 80 || color_player == 100))
		return true;

	return false;
}*/

void CBot::DoTasks()
{
	m_CurrentTask = m_Tasks.CurrentTask();

	// Check if the current task is timed out
	if (m_CurrentTask != nullptr)
	{
		if (m_CurrentTask->TimedOut())
		{
			// fail it
			m_Tasks.FinishSchedule(m_CurrentTask->GetScheduleId());
			m_CurrentTask = m_Tasks.CurrentTask();
		}
		else // fail other schedules we havent done yet that we wanted to do a while back !
		{
			m_Tasks.RemoveTimedOutSchedules();
			m_CurrentTask = m_Tasks.CurrentTask();
		}
	}

	if (m_CurrentTask != nullptr)
	{
		bool bDone = false;

		// PathFound will be true when a BOT_FIND_PATH is done sucessfully.
		// this allows other tasks to know a path has been worked out to go to
		// a task, so we don't keep looking for one.

		bool bPathFound = false;
		bool bTaskFailed = false;

		//		bool bGotPath = m_CurrentTask->HasPath();

		// May need to create a new task in some cases
		// a bit crap, should just add them on the fly (do this sometimes)
		CBotTask TaskToAdd = CBotTask(BOT_TASK_NONE);
		eBotTask iTask = m_CurrentTask->Task();

		m_bLookForNewTasks = false;
		m_bHasAskedForOrder = false;

		RemoveCondition(BOT_CONDITION_TASKS_CORRUPTED);

		// TASK_CODE
		switch (iTask)
		{
			/////////////////////////////////
			//
			//	TFC TASKS
			//
			/////////////////////////////////
		/*case BOT_TASK_TFC_BUILD_SENTRY:

			if (HasCondition(BOT_CONDITION_STOPPED_BUILDING))
			{
				RemoveCondition(BOT_CONDITION_STOPPED_BUILDING);
				bTaskFailed = true;
				break;
			}

			StopMoving();

			if (m_fNextBuildTime > gpGlobals->time) // fail
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskInt() == 0)
			{
				UTIL_MakeVectors(pev->v_angle);

				m_CurrentTask->SetVector(pev->origin + gpGlobals->v_forward * 100);
				m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;

				FakeClientCommand(m_pEdict, "build 2");

				if (HasCondition(BOT_CONDITION_TASKS_CORRUPTED))
				{
					//RemoveCondition(BOT_CONDITION_TASKS_CORRUPTED);
					break;
				}

				//FakeClientCommand(m_pEdict,"menuselect 2");

				m_CurrentTask->SetInt(1);
				m_CurrentTask->SetTimeToComplete(RANDOM_FLOAT(8.0f, 10.0f));

				// look for current sentries around player and ignore it for finding my sentry
				//char *classname[1] = {"building_sentrygun"};

				//m_CurrentTask->SetEdict(UTIL_FindNearestEntity(classname,1,pev->origin,200.0f,true));
			}
			else
			{
				if (getSentry() != NULL)
				{
					m_Tasks.FinishedCurrentTask();
					//		}

						//	if ( HasBuiltSentry() )
							//{
					int iSched = m_CurrentTask->GetScheduleId();

					//m_vSentry = pev->origin;

					//char *classname[1] = {"building_sentrygun"};

					//m_pSentry.Set(UTIL_FindNearestEntity(classname,1,m_CurrentTask->TaskVector(),100.0f,true,m_CurrentTask->TaskEdict()));

					//m_Tasks.FinishedCurrentTask();
					AddPriorityTask(CBotTask(BOT_TASK_TFC_REPAIR_BUILDABLE, iSched, getSentry()));
					AddPriorityTask(CBotTask(BOT_TASK_TFC_ROTATE_SENTRY, iSched));
				}
			}
			break;

			// take edict of sentry
		case BOT_TASK_TFC_ROTATE_SENTRY:
		{
			Vector ideal = UTIL_FurthestVectorAroundYaw(this);//m_CurrentTask->TaskVector();

			char* classname[1] = { "building_sentrygun_base" };

			edict_t* sentry = UTIL_FindNearestEntity(classname, 1, pev->origin, 120.0f, true);

			if (sentry)
			{
				float fAngle = UTIL_YawAngleBetweenOrigin(&sentry->v, ideal);

				fAngle += 180.0f;

				if (fAngle >= 23 && fAngle < 70)
					FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
				else if (fAngle >= 70 && fAngle < 113)
				{
					FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
					FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
				}
				else if (fAngle >= 113 && fAngle < 158)
				{
					FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
					FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
					FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
				}
				else if (fAngle >= 158)
				{
					FakeClientCommand(m_pEdict, "rotatesentry180");

					if (fAngle >= 203)
					{
						FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree

						if (fAngle >= 248)
						{
							FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree

							if (fAngle >= 296)
								FakeClientCommand(m_pEdict, "rotatesentry"); // 45 degree
						}
					}
				}
			}

			bDone = true;
		}
		break;
		case BOT_TASK_TFC_REPAIR_BUILDABLE:
		{
			edict_t* pSentry = m_CurrentTask->TaskEdict();

			if (!HasCondition(BOT_CONDITION_SEE_TASK_EDICT))
			{
				bTaskFailed = true;
				break;
			}

			if (pSentry == NULL)
				// ERROR!!
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

			if (!IsCurrentWeapon(TF_WEAPON_SPANNER))
			{
				TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), NULL, TF_WEAPON_SPANNER);
				// forget the task for changing weaps for now
				if ( !SwitchWeapon(TF_WEAPON_SPANNER) )
				{
					// fault
					bTaskFailed = true;
					break;
				}
				break;
			}

			if (DistanceFromEdict(pSentry) < 64 || pev->groundentity == pSentry)
			{
				if (m_CurrentTask->TaskInt() == 0)
				{
					m_CurrentTask->SetInt(1);
					m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(2.0f, 3.0f));
				}

				if (RANDOM_LONG(1, 10) <= 1)
					PrimaryAttack();

				Duck();

				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					bDone = true;
					break;
				}

				StopMoving();
			}
			else
				SetMoveVector(EntityOrigin(pSentry));
		}
		break;
		case BOT_TASK_TFC_BUILD_TELEPORT_ENTRANCE:

			if (HasCondition(BOT_CONDITION_STOPPED_BUILDING))
			{
				RemoveCondition(BOT_CONDITION_STOPPED_BUILDING);
				bTaskFailed = true;
				break;
			}

			if (m_fNextBuildTime > gpGlobals->time) // fail
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetInt(1);
				FakeClientCommand(m_pEdict, "build 4");

				if (HasCondition(BOT_CONDITION_TASKS_CORRUPTED))
				{
					//RemoveCondition(BOT_CONDITION_TASKS_CORRUPTED);
					break;
				}
			}

			bDone = builtTeleporterEntrance();

			break;
		case BOT_TASK_TFC_BUILD_TELEPORT_EXIT:

			if (HasCondition(BOT_CONDITION_STOPPED_BUILDING))
			{
				RemoveCondition(BOT_CONDITION_STOPPED_BUILDING);
				bTaskFailed = true;
				break;
			}

			if (m_fNextBuildTime > gpGlobals->time) // fail
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetInt(1);
				FakeClientCommand(m_pEdict, "build 5");

				if (HasCondition(BOT_CONDITION_TASKS_CORRUPTED))
				{
					//RemoveCondition(BOT_CONDITION_TASKS_CORRUPTED);
					break;
				}
			}

			bDone = builtTeleporterExit();

			break;
		case BOT_TASK_TFC_BUILD_DISPENSER:
		{
			if (HasCondition(BOT_CONDITION_STOPPED_BUILDING))
			{
				RemoveCondition(BOT_CONDITION_STOPPED_BUILDING);
				bTaskFailed = true;
				break;
			}

			if (m_fNextBuildTime > gpGlobals->time) // fail
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetInt(1);
				FakeClientCommand(m_pEdict, "build 1");

				if (HasCondition(BOT_CONDITION_TASKS_CORRUPTED))
				{
					//RemoveCondition(BOT_CONDITION_TASKS_CORRUPTED);
					break;
				}
			}
			//FakeClientCommand(m_pEdict,"menuselect 1");

			if (m_bBuiltDispenser)
				bDone = true;
		}
		break;
		case BOT_TASK_TFC_DETONATE_DISPENSER:
		{
			if ( m_fBuildTime > gpGlobals->time ) // fail
			{
				bTaskFailed = true;
				break;
			}

			FakeClientCommand(m_pEdict, "detdispenser");
			//FakeClientCommand(m_pEdict,"build");
			//FakeClientCommand(m_pEdict,"menuselect 7");

			bDone = true;
		}
		break;
		case BOT_TASK_IMPULSE:
			Impulse(m_CurrentTask->TaskInt());
			bDone = true;
			break;
		case BOT_TASK_WAIT_FOR_RESOURCE_TOWER_BUILD:
			if (!gBotGlobals.IsConfigSettingOn(BOT_CONFIG_WAIT_AT_RESOURCES) || EntityIsCommander(NULL))
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskEdict() == NULL)
			{
				bTaskFailed = true;
				break;
			}

			if (UTIL_FuncResourceIsOccupied(m_CurrentTask->TaskEdict()))
			{
				bDone = true;
				break;
			}
			else if (!m_CurrentTask->TaskInt())
			{
				Impulse((int)ORDER_REQUEST);
				m_CurrentTask->SetInt(1);
			}

			m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_ENEMY;
			StopMoving();

			break;
		case BOT_TASK_TFC_DETONATE_ENTRY_TELEPORT:
			FakeClientCommand(m_pEdict, "detentryteleporter");
			bDone = true;
			break;
		case BOT_TASK_TFC_DETONATE_EXIT_TELEPORT:
			FakeClientCommand(m_pEdict, "detexitteleporter");
			bDone = true;
			break;
			// Feign, taskint = 0 for silent feign,
			// 1 for non silent feign
		case BOT_TASK_TFC_FEIGN_DEATH:
		{
			if (m_CurrentTask->TaskInt() == 0)
				FakeClientCommand(m_pEdict, "feign");
			else
				FakeClientCommand(m_pEdict, "sfeign");

			m_CurrentLookTask = BOT_LOOK_TASK_NONE;

			bDone = true;
		}
		break;
		case BOT_TASK_TFC_DISGUISE:
		{
			StopMoving();

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(12.0f, 15.0f));

				m_CurrentTask->SetInt(1);

				FakeClientCommand(m_pEdict, "disguise_enemy %d", RANDOM_LONG(1, 9));
			}
			else
			{
				if (m_bIsDisguised)
				{
					bDone = true;
				}
				else if (m_CurrentTask->TaskFloat() < gpGlobals->time)
					bTaskFailed = true;
			}
		}
		break;
		case BOT_TASK_TFC_SNIPE:
		{
			StopMoving();

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetVector(UTIL_FurthestVectorAroundYaw(this));

				if (m_CurrentTask->TaskFloat() == 0)
					m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(30.0f, 60.0f));

				if (m_iCurrentWaypointIndex == -1)
					m_iCurrentWaypointIndex = WaypointLocations.NearestWaypoint(pev->origin, 100, -1);

				m_CurrentTask->SetInt(m_iCurrentWaypointIndex + 1);
			}
			else
			{
				if (DistanceFrom(WaypointOrigin(m_CurrentTask->TaskInt()), true) > 48)
					SetMoveVector(WaypointOrigin(m_CurrentTask->TaskInt()));
			}

			if (!IsCurrentWeapon(TF_WEAPON_SNIPERRIFLE))
			{
				CBotWeapon* pRifle = m_Weapons.GetWeapon(TF_WEAPON_SNIPERRIFLE);

				if (pRifle && pRifle->PrimaryAmmo() > 2)
				{
					SwitchWeapon(TF_WEAPON_SNIPERRIFLE);
				}
				else
				{
					// automatically flushes tasks
					FindBackPack(0, 0, 0, 20, true, true, 0);
					//NeedMetal(true,true,0);
					//bTaskFailed = true;
				}
			}
			else if (m_CurrentTask->TaskFloat() < gpGlobals->time)
			{
				bDone = true;
			}
			else
			{
				PrimaryAttack();
			}
		}
		break;
		case BOT_TASK_TFC_PLACE_DETPACK:
		{
			if (!m_CurrentTask->HasPath())
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(4.0f, 5.0f));
				m_CurrentTask->SetInt(1);
			}

			FakeClientCommand(m_pEdict, "+det5");

			if (m_CurrentTask->TaskFloat() < gpGlobals->time)
			{
				//bDone = true;

				FakeClientCommand(m_pEdict, "-det5");

				m_fLastPlaceDetpack = gpGlobals->time;

				m_Tasks.FinishedCurrentTask();
				RunForCover(GetGunPosition(), true, 0);
			}
		}
		break;
		case BOT_TASK_TFC_CONC_JUMP:
		case BOT_TASK_TFC_ROCKET_JUMP:
			break;
		case BOT_TASK_TFC_PLACE_PIPES:
		{
			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			StopMoving();
			Duck();

			if (!IsCurrentWeapon(TF_WEAPON_PL))
			{
				if (!SwitchWeapon(TF_WEAPON_PL))
				{
					bTaskFailed = true;
					break;
				}
			}

			CBotWeapon* pWeapon = m_Weapons.GetWeapon(TF_WEAPON_PL);

			if (pWeapon == NULL)
			{
				bTaskFailed = true;
				break;
			}
			else
			{
				if (m_CurrentTask->TaskInt() == 0)
				{
					if (pWeapon->NeedToReload())
					{
						if (m_iLastFailedTask == BOT_TASK_RELOAD)
						{
							bTaskFailed = true;
							break;
						}
						else
							TaskToAdd = CBotTask(BOT_TASK_RELOAD, m_CurrentTask->GetScheduleId());
					}
					else
					{
						m_CurrentTask->SetInt(1);
						m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(7.0f, 9.0f));

						m_bPlacedPipes = true;
						m_vPipeLocation = m_CurrentTask->TaskVector();
					}
				}
				else
				{
					if (RANDOM_LONG(1, 10) <= 1)
						PrimaryAttack();
				}
			}

			// keep firing until fired all
			bDone = m_CurrentTask->TaskFloat() < gpGlobals->time;
		}
		break;
		case BOT_TASK_TFC_DETONATE_PIPES:
		{
			SecondaryAttack();

			bDone = true;
		}
		break;*/
		/////////////////////////////////
		//
		//	END TFC TASKS
		//
		/////////////////////////////////
		case BOT_TASK_PUSH_PUSHABLE:
		{
			// get State first
			int iState = m_CurrentTask->TaskInt();
			// pushable object
			edict_t* pPushable = m_CurrentTask->TaskEdict();

			if (!pPushable || FNullEnt(pPushable))
			{
				// something wrong
				bTaskFailed = true;
				break;
			}

			// origin of where we want to put the pushable
			Vector vOrigin = m_CurrentTask->TaskVector();
			entvars_t* pPushablepev = &pPushable->v;
			float fSize = UTIL_GetBestPushableDistance(pPushable);//pev->size.x+pPushablepev->size.y)/3;

			if (UTIL_AcceptablePushableVector(pPushable, vOrigin))
			{
				// close enough
				bDone = true;
				break;
			}

			if (iState == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(6.0f, 8.0f));
				m_CurrentTask->SetInt(1);
			}
			else if (iState == 1)
			{
				Vector vDesiredPushOrigin;

				vDesiredPushOrigin = UTIL_GetDesiredPushableVector(vOrigin, pPushable);

				if (DistanceFrom(vDesiredPushOrigin) > fSize / 2)
				{
					SetMoveVector(vDesiredPushOrigin);
				}
				else
					m_CurrentTask->SetInt(2);
			}
			else if (iState == 2)
			{
				// line up
				if (!UTIL_IsFacingEntity(pev, pPushablepev))
				{
					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;
				}
				else
					m_CurrentTask->SetInt(3); // next state

				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(6.0f, 8.0f));
			}
			else
			{
				if (RANDOM_LONG(0, 100))
					Use();

				SetMoveVector(vOrigin);
			}

			if (m_CurrentTask->TaskFloat() < gpGlobals->time)
			{
				// time out
				bTaskFailed = true;
				break;
			}
		}
		break;
		case BOT_TASK_WAIT_FOR_FLAG:
			if (m_bHasFlag)
				bDone = true;
			if (DistanceFrom(m_CurrentTask->TaskVector()) > 128)
			{
				bTaskFailed = true;
				break;
			}

			StopMoving();
			m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

			Duck();
			break;
		case BOT_TASK_WAIT_FOR_LIFT:
			// Bot waiting for an entity nearby that could be a lift to stop.
		{
			edict_t* pLift = nullptr;

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;
			StopMoving();

			while ((pLift = UTIL_FindEntityInSphere(pLift, m_CurrentTask->TaskVector(), 72)) != nullptr)
			{
				// Look for potential lifts or doors that are moving nearby and set it to the lift
				if (pLift->v.effects & EF_NODRAW)
					continue;
				if (pLift == m_pEdict)
					continue;
				if (std::strncmp("func_door", STRING(pLift->v.classname), 9) == 0)
				{
					bDone = true;
					break;
				}
				if (std::strncmp("func_plat", STRING(pLift->v.classname), 9) == 0)
				{
					bDone = true;
					break;
				}
				if (std::strncmp("func_train", STRING(pLift->v.classname), 10) == 0)
				{
					bDone = true;
					break;
				}
			}

			if (bDone == false)
			{
				if (m_CurrentTask->TaskInt() == 0)
				{
					// Wait ten seconds max
					m_CurrentTask->SetFloat(gpGlobals->time + 10.0f);
					m_CurrentTask->SetInt(1);
				}
				else if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					bDone = true;
				}
			}
		}
		break;
		case BOT_TASK_RELOAD:
			UpdateCondition(BOT_CONDITION_CANT_SHOOT);

			if (m_pCurrentWeapon == nullptr)
			{
				bTaskFailed = true;
			}
			else
			{
				if (m_pCurrentWeapon->HasWeapon(m_pEdict) == false)
				{
					bTaskFailed = true;
					m_pCurrentWeapon = nullptr;
					break;
				}

				if (m_pLastEnemy)
				{
					m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY;
					m_fSearchEnemyTime = gpGlobals->time + 0.5f;
				}

				if (RANDOM_LONG(0, 100) > 0 && !Reload())
				{
					bTaskFailed = true;   // bare hands or a blade: nothing to load (CHANGE 57)
					break;
				}

				if (m_CurrentTask->TaskInt() == 0)
				{
					bool bSetTime = false;

					/*if (gBotGlobals.IsMod(MOD_SVENCOOP))
					{
						if (m_pCurrentWeapon->GetID() == VALVE_WEAPON_SHOTGUN)
						{
							m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(2.0f, 3.0f));
							bSetTime = true;
						}
					}
					else */if (gBotGlobals.IsMod(MOD_BG))
					{
						bSetTime = true;
						m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(2.0f, 3.0f));
					}

					if (!bSetTime)
						m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(0.5f, 1.5f));

					m_CurrentTask->SetInt(1);
				}
				else
				{
					if (m_CurrentTask->TaskFloat() < gpGlobals->time)
						bDone = true;
				}

				if (gBotGlobals.IsMod(MOD_BG))
				{
					// dont crouch as it will make ou move real slow
					pev->button &= ~IN_DUCK;
				}
			}

			break;
		case BOT_TASK_LISTEN_TO_SOUND:
			// Make bot pause for a bit (if no waypoint (done auto))
			// and face sound or if its sound entity is a player on team
			// and shooting then face to what they are shooting if they can
			// see what they're shooting at.
		{
			float fSoundTime = m_CurrentTask->TaskFloat();
			int iState = m_CurrentTask->TaskInt();
			edict_t* pSound = m_CurrentTask->TaskEdict();
			Vector vOrigin;

			if ((m_pEnemy && HasCondition(BOT_CONDITION_SEE_ENEMY)) || IsOnLadder())
			{
				bTaskFailed = true;
				break;
			}
			if (m_iOrderType)
			{
				bTaskFailed = true;
				break;
			}

			if (pSound == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			if (iState == 0)
			{
				fSoundTime = gpGlobals->time + m_CurrentTask->TaskFloat();
				m_CurrentTask->SetFloat(fSoundTime);
				iState = 1;

				vOrigin = pSound->v.origin;
				m_CurrentTask->SetVector(vOrigin);
			}
			else if (iState == 1)
			{
				bool bIsGorge = gBotGlobals.IsNS() && IsGorge();
				vOrigin = pSound->v.origin;

				if (pSound->v.button & IN_ATTACK)
				{
					if (IsInVisibleList(pSound))
					{
						//Vector vSrc;
						//TraceResult tr;

						if (!IsEnemy(pSound))
						{
							// state 2, looking where the player making the sound is looking
							iState = 2;
						}
					}
					else if (!bIsGorge && !m_bHasFlag && m_fInvestigateSoundTime < gpGlobals->time)
					{
						int iGotoWpt = -1;

						m_fInvestigateSoundTime = gpGlobals->time + RANDOM_FLOAT(8.0f, 16.0f);

						// investigate!

						/*switch (gBotGlobals.m_iCurrentMod)
						{
						case MOD_TFC:
							break;
						case MOD_SVENCOOP:
						{
							// dont investigate if heading to an objective waypoint
							TraceResult tr;

							Vector pos;

							UTIL_TraceLine(GetGunPosition(), EntityOrigin(pSound), ignore_monsters, ignore_glass, m_pEdict, &tr);

							if (tr.flFraction < 1.0f)
							{
								pos = tr.vecEndPos;
							}
							else
								pos = EntityOrigin(pSound);

							if (m_iWaypointGoalIndex == -1 || !(WaypointFlags(m_iWaypointGoalIndex) & W_FL_ENDLEVEL))
							{
								iGotoWpt = WaypointLocations.NearestWaypoint(pos, REACHABLE_RANGE, -1, false, false);
							}
						}
						break;
						default:
							break;
						}*/

						//if (iGotoWpt != -1)
							TaskToAdd = CBotTask(BOT_TASK_FIND_PATH, m_CurrentTask->GetScheduleId(), pSound, iGotoWpt, -2);
					}
				}

				m_CurrentTask->SetVector(vOrigin);
			}
			else if (iState == 2)
			{
				UTIL_MakeVectors(pSound->v.v_angle);
				vOrigin = pSound->v.origin + pSound->v.view_ofs + gpGlobals->v_forward * 8192;
				m_CurrentTask->SetVector(vOrigin);
				iState = 3; // look dead ahead
			}

			/*if (gBotGlobals.IsMod(MOD_TFC) && pev->playerclass == TFC_CLASS_SNIPER)
			{
				if (m_Tasks.HasTask(BOT_TASK_TFC_SNIPE))
				{
					PrimaryAttack();
					StopMoving();
				}
			}*/

			m_CurrentTask->SetInt(iState);
			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			if (fSoundTime <= gpGlobals->time)
			{
				bDone = true;

				// more frantic in TS!!!
				if (gBotGlobals.IsMod(MOD_TS))
				{
					if (!m_Tasks.HasTask(BOT_TASK_USE))
						m_fListenToSoundTime = gpGlobals->time + m_fReactionTime * 4.0f;
					else
						m_fListenToSoundTime = gpGlobals->time + RANDOM_FLOAT(4.5f, 10.0f);
				}
				else
				{
					// wait another while before listening to another sound
					m_fListenToSoundTime = gpGlobals->time + RANDOM_FLOAT(3.0f, 5.0f);
				}

				break;
			}
		}
		break;
		/*case BOT_TASK_TFC_DISCARD:
		{
			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			if (m_CurrentTask->TaskFloat() == 0)
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(0.5f, 1.1f));
			else
			{
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					bDone = true;
					FakeClientCommand(m_pEdict, "discard");
				}
			}
		}
		break;*/
		case BOT_TASK_USE_TELEPORTER:
			// set float:- size of teleporter 2d
			// set entity:- destination teleporter
			// set vector:- source teleporter origin
		{
			edict_t* pDestinationTeleporter = m_CurrentTask->TaskEdict();
			edict_t* pSourceTeleporter = reinterpret_cast<edict_t*>(m_CurrentTask->TaskInt());

			Vector vSourceTeleporter = m_CurrentTask->TaskVector();

			/*if (gBotGlobals.IsMod(MOD_TFC) && m_bHasFlag)
			{
				bTaskFailed = true;
				break;
			}*/

			if (pDestinationTeleporter == nullptr || FNullEnt(pDestinationTeleporter) || pDestinationTeleporter->v.effects & EF_NODRAW)
			{
				bTaskFailed = true;
				break;
			}

			if (pSourceTeleporter == nullptr || FNullEnt(pSourceTeleporter) || pSourceTeleporter->v.effects & EF_NODRAW || pSourceTeleporter->v.origin != vSourceTeleporter)
			{
				bTaskFailed = true;
				break;
			}

			if (!FVisible(pSourceTeleporter))
			{
				bTaskFailed = true;
				break;
			}

			if (!RANDOM_LONG(0, 100) && UTIL_PlayerStandingOnEntity(pSourceTeleporter, m_iTeam, m_pEdict))
			{
				bTaskFailed = true;
				break;
			}

			float fDistTeleporterSrc = DistanceFrom(vSourceTeleporter, true);
			float fDistTeleporterDest = DistanceFrom(pDestinationTeleporter->v.origin);

			if (fDistTeleporterSrc > 50 || pev->groundentity != pSourceTeleporter)
			{
				if (fDistTeleporterDest < fDistTeleporterSrc)
					//{
						//if (gBotGlobals.IsMod(MOD_TFC))
						//	usedTeleporter(pSourceTeleporter);

						//bDone = true;
						//break;
					//}
					//else
				{
					if (gBotGlobals.IsNS())
					{
						if (pev->groundentity->v.iuser3 == AVH_USER3_PHASEGATE && pev->groundentity != pDestinationTeleporter)
							TaskToAdd = CBotTask(BOT_TASK_USE, m_CurrentTask->GetScheduleId(), pev->groundentity);
					}

					SetMoveVector(vSourceTeleporter);

					if (fDistTeleporterSrc < 100)
						m_fIdealMoveSpeed = m_fMaxSpeed / 2;
				}
			}
			else
			{
				if (gBotGlobals.IsNS())
				{
					if (pev->groundentity->v.iuser3 == AVH_USER3_PHASEGATE)
						TaskToAdd = CBotTask(BOT_TASK_USE, m_CurrentTask->GetScheduleId(), pev->groundentity);
					else
						bTaskFailed = true;
				}
				/*else if (gBotGlobals.IsMod(MOD_TFC))
				{
					StopMoving();
					m_CurrentTask->SetFloat(1);
				}*/
			}

			break;
		}
		case BOT_TASK_WAIT_AND_FACE_VECTOR:

			if (m_pEnemy || HasCondition(BOT_CONDITION_SEE_ENEMY))
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			StopMoving();

			if (m_CurrentTask->TaskInt() == 1)
			{
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
					bDone = true;
			}
			else
			{
				// init.
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_CurrentTask->SetInt(1);
			}

			break;
		case BOT_TASK_FACE_VECTOR:

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			if (m_CurrentTask->TaskInt() == 1)
			{
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
					bDone = true;
			}
			else
			{
				// init.
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_CurrentTask->SetInt(1);
			}

			break;
		case BOT_TASK_FACE_EDICT:
		{
			if (!m_CurrentTask->TaskEdict())
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

			if (m_CurrentTask->TaskInt() == 1) // is "state 1"
			{
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
					bDone = true;
			}
			else
			{
				// init.

			   // look at entity for ... taskfloat() seconds
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_CurrentTask->SetInt(1); // set "state 1"
			}

			break;
			/*		m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

							bDone = UTIL_IsFacingEnt(pTaskEdict);*/
		}
		case BOT_TASK_GOTO_OBJECT:/*
			// Bit of a crap task I never use, many tasks in one... remove it soon
			{
				edict_t *pGotoObject = m_CurrentTask->TaskEdict();

				if ( pGotoObject == NULL )
					bDone = true;
				else if ( FNullEnt(pGotoObject) )
					bDone = true;
				else
				{
					float fUpdatePathTime = m_CurrentTask->TaskVector().x; // need to improvise here.. use X vector to get time
					float fDistanceToReach = m_CurrentTask->TaskFloat();

					bool bRunToEdict = false;
					bool bTryNewPath = false;

					if ( DistanceFrom(EntityOrigin(pGotoObject)) <= fDistanceToReach )
					{
						bDone = true;
						break;
					}
					else if ( m_iLastFailedTask == BOT_TASK_FIND_PATH )
					{
						bDone = true;
						break;
					}
					else if ( (pGotoObject->v.velocity.Length() > 0) )
					{
						bTryNewPath = true;
					}
					//else if ( (m_iWaypointGoalIndex == -1) && (m_iPrevWaypointGoalIndex != -1) )
					//{
					//	bTryNewPath = true;
					//}
					else if ( bGotPath == false )
					{
						if ( HasCondition(BOT_CONDITION_SEE_TASK_EDICT) )
						{
							bRunToEdict = true;
						}
						else
						{
							TaskToAdd = CBotTask(BOT_TASK_FIND_PATH,m_CurrentTask->GetScheduleId(),pGotoObject);
						}
					}

					if ( bTryNewPath )
					{
						if ( fUpdatePathTime < gpGlobals->time )
							m_CurrentTask->SetVector(Vector(gpGlobals->time + 1.0f,0,0)); // set the X component of vector to new time

						TaskToAdd = CBotTask(BOT_TASK_FIND_PATH,m_CurrentTask->GetScheduleId(),pGotoObject,m_iWaypointGoalIndex);
					}
					else if ( bRunToEdict )
					{
						SetMoveVector(EntityOrigin(pGotoObject));

						m_fUpdateWaypointTime = gpGlobals->time + 1.0f;
					}

					m_bMoveToIsValid = true;
				}
			}*/
			break;
		case BOT_TASK_FIND_ENEMY_PATH:

			m_fIdealMoveSpeed = m_fMaxSpeed / 2;

			UpdateCondition(BOT_CONDITION_CANT_SHOOT);

			break;
		case BOT_TASK_ALIEN_EVOLVE:
			// Evolve to another alien species in NS
			// TaskInt holds the species type.
			if (m_CurrentTask->TaskInt() == 0)
			{
				bTaskFailed = true;
				break;
			}

			Impulse(m_CurrentTask->TaskInt());

			bDone = true;
			break;
		case BOT_TASK_FOLLOW_ENEMY:
			break;
		case BOT_TASK_AVOID_OBJECT:
			// A task that sets the "avoid entity" to task edict.
			// avoid entity is handled in movement code.
		{
			int iState = m_CurrentTask->TaskInt();
			m_pAvoidEntity = m_CurrentTask->TaskEdict();

			if (m_pAvoidEntity == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			if (iState == 0)
			{
				//
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());

				// update state
				m_CurrentTask->SetInt(1);
			}
			else if (m_CurrentTask->TaskFloat() <= gpGlobals->time)
			{
				bDone = true;
				break;
			}
		}
		break;
		case BOT_TASK_BUILD_ALIEN_STRUCTURE:
			// in NS, make gorge build a structure held in taskInt (iuser3)
		{
			int iToBuild = m_CurrentTask->TaskInt();
			bool bBuild = true;

			if (!iToBuild)
			{
				bTaskFailed = true;
				break;
			}

			if (iToBuild == ALIEN_BUILD_HIVE)
			{
				edict_t* pHive = m_CurrentTask->TaskEdict();

				if (pHive == nullptr)
				{
					bTaskFailed = true;
					break;
				}

				if (!UTIL_CanBuildHive(&pHive->v))//pHive->v.iuser4 & MASK_BUILDABLE)
				{
					bDone = true;
					break;
				}

				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

				Vector vOrigin = EntityOrigin(pHive);

				if ((vOrigin - pev->origin).Length2D() > 320)
				{
					SetMoveVector(vOrigin);
					bBuild = false;
				}
				else
				{
					StopMoving();

					FakeClientCommand(m_pEdict, "say_team \"Building Hive\"");
				}
			}
			else if (iToBuild == ALIEN_BUILD_RESOURCES)
			{
				edict_t* pFuncResource = m_CurrentTask->TaskEdict();

				if (pFuncResource == nullptr)
				{
					bTaskFailed = true;
					break;
				}

				if (UTIL_FuncResourceIsOccupied(pFuncResource))
				{
					// Already a resource tower here
					bTaskFailed = true;
					break;
				}

				// Need to face the right direction
				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

				if (!UTIL_IsFacingEntity(pev, &pFuncResource->v))
				{
					bBuild = false;
				}
				else
				{
					Vector vOrigin = EntityOrigin(pFuncResource);
					TraceResult tr;
					bBuild = true;

					UTIL_TraceLine(GetGunPosition(), vOrigin, dont_ignore_monsters, ignore_glass, m_pEdict, &tr);

					if (tr.pHit)
					{
						if (tr.pHit->v.iuser3 == AVH_USER3_RESTOWER ||
							tr.pHit->v.iuser3 == AVH_USER3_ALIENRESTOWER)
						{
							bBuild = false;
						}
					}

					if (bBuild)
					{
						AddVisitedResourceTower(pFuncResource);
						FakeClientCommand(m_pEdict, "say_team \"Building Resource Tower\"");
					}
				}
			}

			if (bBuild)
			{
				// set next build time so we dont keep trying to build...
				m_fNextBuildTime = gpGlobals->time + 1.0f;
				Impulse(iToBuild);
				// only try once
				//bDone = true;
				m_Tasks.FinishedCurrentTask();

				if (iToBuild != ALIEN_BUILD_HIVE)
				{
					UTIL_MakeVectors(pev->v_angle);
					AddPriorityTask(CBotTask(BOT_TASK_FACE_VECTOR, 0, nullptr, 0, 0.75, pev->origin + gpGlobals->v_forward * 64));
				}
			}
		}
		break;
		case BOT_TASK_WAIT_FOR_BOT_AT_WPT:
		{
			int iWpt = m_CurrentTask->TaskInt();
			edict_t* pBotEdict = m_CurrentTask->TaskEdict();

			if (iWpt == -1 || !pBotEdict)
			{
				bTaskFailed = true;
				break;
			}

			if (m_CurrentTask->TaskFloat() == 0.0f)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(4.0f, 6.0f));//Use RANDOM_FLOAT instead? [APG]RoboCop[CL]
			}

			CBot* pBot = UTIL_GetBotPointer(pBotEdict);

			if (!pBot)
			{
				bTaskFailed = true;
				break;
			}

			Vector vWptOrigin = WaypointOrigin(iWpt);

			StopMoving();

			bDone = m_CurrentTask->TaskFloat() < gpGlobals->time || DistanceFrom(vWptOrigin) <= pBot->DistanceFrom(vWptOrigin);
		}
		break;
		case BOT_TASK_DROP_WEAPON:
			// queued on a message that may be out of date by now: TS throws what is in the hand, so only a gun that is empty
			// (CHANGE 45); with a kit HandThink takes out another instead
			if (!gBotGlobals.IsMod(MOD_TS) || (CVAR_GET_FLOAT("rcbot_kit_only") <= 0.0f && hand::spent(HandRead())))
				FakeClientCommand(m_pEdict, "drop");
			bDone = true;
			break;
		case BOT_TASK_SECONDARY_ATTACK:

			SecondaryAttack();

			bDone = true;
			break;
		case BOT_TASK_ALIEN_UPGRADE:
		{
			int iDesiredUpgrade = m_CurrentTask->TaskInt();

			switch (iDesiredUpgrade)
			{
			case BOT_UPGRADE_DEF:
				// TODO: allow bots to choose upgrades depending on how well they did with them.
				Impulse(RANDOM_LONG(static_cast<int>(ALIEN_EVOLUTION_ONE), static_cast<int>(ALIEN_EVOLUTION_THREE)));
				break;
			case BOT_UPGRADE_MOV:
				Impulse(RANDOM_LONG(static_cast<int>(ALIEN_EVOLUTION_TEN), static_cast<int>(ALIEN_EVOLUTION_TWELVE)));
				break;
			case BOT_UPGRADE_SEN:
				Impulse(RANDOM_LONG(static_cast<int>(ALIEN_EVOLUTION_SEVEN), static_cast<int>(ALIEN_EVOLUTION_NINE)));
				break;
			}

			bDone = true;
		}
		break;
		case BOT_TASK_FOLLOW_LEADER:
		{
			Vector vLeaderOrigin;

			//m_pSquadLeader = m_CurrentTask->TaskEdict();

			if (m_pSquadLeader == nullptr || m_stSquad == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

			if (gBotGlobals.IsNS())
			{
				if (IsLerk())
				{
					if (!onGround()) // flying
					{
						m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;
					}
				}
				// can become gorge on squad if gestating to gorge in a squad
				else if (IsGorge())
				{
					gBotGlobals.m_Squads.removeSquadMember(m_stSquad, m_pEdict);
					m_pSquadLeader = nullptr;
					bTaskFailed = true;
					break;
				}
			}

			vLeaderOrigin = EntityOrigin(m_pSquadLeader);

			if (HasCondition(BOT_CONDITION_SQUAD_LEADER_DEAD))
			{
				// Pick a new leader or become new leader or stop following

				if (m_stSquad)
				{
					gBotGlobals.m_Squads.ChangeLeader(m_stSquad);
					m_CurrentTask->SetEdict(m_pSquadLeader);
				}
				else
				{
					// stop following
					bTaskFailed = true;
					break;
				}
			}
			else
			{
				bool bFindPath = false;
				Vector vMoveTo = m_stSquad->GetFormationVector(m_pEdict);

				if (gBotGlobals.m_pListenServerEdict && !IS_DEDICATED_SERVER() && gBotGlobals.IsDebugLevelOn(BOT_DEBUG_NAV_LEVEL))
				{
					WaypointDrawBeam(gBotGlobals.m_pListenServerEdict, m_pSquadLeader->v.origin, vMoveTo, 16, 0, 255, 255, 255, 255, 10);
				}

				if (DistanceFrom(vMoveTo, true) > m_stSquad->GetSpread()) // 2d distance (true for twoD)
					bFindPath = true;
				else
				{
					SayInPosition();

					StopMoving();
				}

				if (!bFindPath || HasCondition(BOT_CONDITION_SEE_SQUAD_LEADER))
					// set up bot formation position
				{
					if (bFindPath)
						SetMoveVector(vMoveTo);

					if (m_pSquadLeader->v.flags & FL_DUCKING)
						Duck();

					m_CurrentTask->SetPathInfo(false);

					m_iCurrentWaypointIndex = -1;
					m_iWaypointGoalIndex = -1;
					m_iPrevWaypointIndex = -1;
				}
				else if (bFindPath)
				{
					// look for squad leader

					if (!m_CurrentTask->HasPath())
					{
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, m_CurrentTask->GetScheduleId(), m_pSquadLeader, -1));
						m_CurrentTask->SetPathInfo(true);
					}
					else
						bTaskFailed = true;
				}
			}
		}
		break;
		case BOT_TASK_TYPE_MESSAGE:
			// Stop and simulate typing for some time and 'plop out' message
		{
			m_CurrentLookTask = BOT_LOOK_TASK_NONE;

			StopMoving();

			if (m_CurrentTask->TaskFloat() != 0.0f)
			{
				if (m_CurrentTask->TaskFloat() <= gpGlobals->time)
				{
					HumanizeString(m_szChatString);

					if (m_CurrentTask->TaskInt() == 1) // team only
						FakeClientCommand(m_pEdict, "say_team \"%s\"", m_szChatString);
					else
						FakeClientCommand(m_pEdict, "say \"%s\"", m_szChatString);

					m_szChatString[0] = '\0';

					bDone = true;
				}
			}
			else
			{
				if (m_szChatString[0])
				{
					float fTimeToComplete = static_cast<float>(std::strlen(m_szChatString)) / BOT_CHAT_TYPE_SPEED_SEC;

					m_CurrentTask->SetFloat(gpGlobals->time + fTimeToComplete);
				}
				else
				{
					bTaskFailed = true;
					m_szChatString[0] = 0;
				}
			}
		}
		break;
		case BOT_TASK_FIND_WEAPON:
			// crap task :p
			break;
		case BOT_TASK_THROW_GRENADE:
			switch (gBotGlobals.m_iCurrentMod)
			{
				/*case MOD_TFC:
					FakeClientCommand(m_pEdict, "+gren1");
					FakeClientCommand(m_pEdict, "-gren1");
					bDone = true;
					break;
				case MOD_SVENCOOP:
					break;*/
			case MOD_GEARBOX:

				if (HasWeapon(VALVE_WEAPON_HANDGRENADE))
				{
					if (IsCurrentWeapon(VALVE_WEAPON_HANDGRENADE))
					{
						if (m_CurrentTask->TaskInt() == 0)
						{
							Vector vOrigin, vAngle;

							vOrigin = m_CurrentTask->TaskVector();
							vAngle = UTIL_VecToAngles(vOrigin - GetGunPosition());
							vAngle.x -= RANDOM_FLOAT(20.0f, 30.0f); // add extra height
							vAngle.x = std::max(vAngle.x, -89.0f);

							UTIL_FixAngles(&vAngle);

							UTIL_MakeVectors(vAngle);

							m_CurrentTask->SetInt(1);

							m_CurrentTask->SetVector(GetGunPosition() + gpGlobals->v_forward * 320);

							// gren hold time
							m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(0.5f, 1.0f));
						}
						else
						{
							UpdateCondition(BOT_CONDITION_CANT_SHOOT);

							if (m_CurrentTask->TaskFloat() < gpGlobals->time)
							{
								bDone = true;
								TaskToAdd = CBotTask(BOT_TASK_WAIT, m_CurrentTask->GetScheduleId(), nullptr, 0, RANDOM_FLOAT(2.1f, 3.5f));
							}
							else
							{
								// prime grenade
								PrimaryAttack();
							}
						}

						StopMoving();
					}
					else
						TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr,
							VALVE_WEAPON_HANDGRENADE, 0.0f, Vector(0, 0, 0),
							m_CurrentTask->TimeToComplete());

					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;
				}
				else
					bTaskFailed = true;

				break;
			default:
				bTaskFailed = true;
			}
			break;
		case BOT_TASK_RUN_PATH:
			// was going to use, never did
			break;
		case BOT_TASK_FIND_PATH:
		{
			edict_t* pTaskEdict = m_CurrentTask->TaskEdict();

			m_fIdealMoveSpeed = m_fMaxSpeed;

			/*if (gBotGlobals.IsMod(MOD_TFC) && pev->playerclass == TFC_CLASS_SPY && m_bIsDisguised && !m_bHasFlag && pev->iuser3 == 1)
			{
				TaskToAdd = CBotTask(BOT_TASK_TFC_FEIGN_DEATH, 0);
				bTaskFailed = true;
				break;
			}*/

			if (m_CurrentTask->HasPath() == false) // if we haven't found a path yet
			{
				int iPathResult;
				// if current paths to go to are still valid
				// keep walking through them else stop moving
				if (m_stBotPaths.IsEmpty())
				{
					if (!m_bNotFollowingWaypoint)
					{
						StopMoving();
					}
				}

				// dont muck up the tasks
				//UpdateCondition(BOT_CONDITION_CANT_SHOOT);

				if (m_CurrentTask->TaskFloat() == -3) // Pending path...
				{
					// WTF???
					if (m_iCurrentWaypointIndex == -1)
						m_iCurrentWaypointIndex = WaypointLocations.NearestWaypoint(pev->origin, REACHABLE_RANGE, m_iLastFailedWaypoint, true, false, true);

					if ((iPathResult = BotNavigate_AStarAlgo(this, m_iCurrentWaypointIndex, m_iWaypointGoalIndex, true)) < 0)
					{
						if (iPathResult == -1) // No path found
						{
							bTaskFailed = true;
						}
						else if (iPathResult == -2) // Still pending path
							break;

						break;
					}

					if (m_stBotPaths.IsEmpty() || *m_stBotPaths.GetHeadInfoPointer() != m_iCurrentWaypointIndex)
						m_stBotPaths.Push(m_iCurrentWaypointIndex);

					m_bMoveToIsValid = true;

					bPathFound = true;

					m_CurrentTask->SetPathInfo(true);
					m_FailedGoals.Destroy();

					if (m_CurrentTask->TaskFloat() == -2)
					{
						// Just find the path and bail out
						bDone = true;
					}

					m_CurrentTask->SetFloat(1.0f);
				}
				else if (m_CurrentTask->TaskFloat() == -2 || m_fFindPathTime < gpGlobals->time)
				{
					// Update waypoint goal index
					// "BotNavigate_NextWaypoint" will know it
					// has changed by looking at PrevWaypointGoalIndex
					// and work out a new path.

					bool bFindPath = true;

					// Don't want to keep doing this each frame
					m_fFindPathTime = gpGlobals->time + 0.5f;

					if (m_CurrentTask->TaskFloat() == -1 && m_CurrentTask->TaskInt() == -1)
					{
						m_CurrentTask->SetInt(WaypointFindRandomGoal(m_pEdict, m_iTeam, &m_FailedGoals));
						//m_CurrentTask->SetInt(WaypointFindRandomGoal(pev->origin,this->m_pEdict,REACHABLE_RANGE,this->m_iTeam,m_iLastFailedWaypointGoal));

						m_iWaypointGoalIndex = m_CurrentTask->TaskInt();

						if (m_iWaypointGoalIndex != -1)
							m_CurrentTask->SetVector(WaypointOrigin(m_iWaypointGoalIndex));
						else
						{
							bTaskFailed = true;
							break;
						}
					}
					else
					{
						Vector vOrigin;
						if (pTaskEdict)
						{
							vOrigin = EntityOrigin(pTaskEdict);
							m_CurrentTask->SetVector(vOrigin);

							m_iWaypointGoalIndex = NearestWaypointToOrigin(vOrigin, m_iLastFailedWaypoint, &m_FailedGoals);
						}
						else if (m_CurrentTask->TaskFloat() == 0.0f)
						{
							m_CurrentTask->SetFloat(1.0f);

							vOrigin = m_CurrentTask->TaskVector();

							m_iWaypointGoalIndex = NearestWaypointToOrigin(vOrigin, m_iLastFailedWaypoint, &m_FailedGoals);
						}
						else
						{
							m_iWaypointGoalIndex = m_CurrentTask->TaskInt();
							//m_CurrentTask->SetVector(WaypointOrigin(m_iWaypointGoalIndex));
						}
					}

					// No waypoint at goal?? can't find path
					if (m_iWaypointGoalIndex == -1)
					{
						bTaskFailed = true;
						break;
					}

					//if ( m_iCurrentWaypointIndex == -1 )
					//{
					m_iCurrentWaypointIndex = WaypointLocations.NearestWaypoint(pev->origin, REACHABLE_RANGE, m_iLastFailedWaypoint);

					m_CurrentTask->SetInt(m_iWaypointGoalIndex);

					if (m_iCurrentWaypointIndex == -1)
					{
						bTaskFailed = true;
						break;
					}

					// commented code below
					// checks the bots current stored paths
					// to see if it could re-use it..

					// was never useful and messed up the bots path
					// but might be useful If it woks properly

					/*if ( !m_stBotPaths.IsEmpty() )
					{
						dataStack<int> tempStack;
						dataQueue<int> newPaths;

						int iWpt;

						bool bPathFound = false;

						bool bFoundCurrent = false;
						bool bFoundGoal = false;

						tempStack = m_stBotPaths;

						while ( !tempStack.IsEmpty() )
						{
							iWpt = tempStack.ChooseFromStack();

							if ( bFoundCurrent )
							{
								newPaths.Add(iWpt);

								if ( iWpt == m_iWaypointGoalIndex )
								{
									bPathFound = true;
									break;
								}
							}
							else if ( bFoundGoal )
							{
								newPaths.AddFront(iWpt);

								if ( iWpt == m_iCurrentWaypointIndex )
								{
									bPathFound = true;
									break;
								}
							}
							else
							{
								bFoundCurrent = (iWpt == m_iCurrentWaypointIndex);
								bFoundGoal = (iWpt == m_iWaypointGoalIndex);
							}
						}

						if ( bPathFound )
						{
							dataQueue<int> tempQueue;
							tempStack.Init();

							m_stBotPaths.Destroy();

							tempQueue = newPaths;

							while ( !tempQueue.IsEmpty() )
							{
								m_stBotPaths.Push(tempQueue.ChooseFrom());
							}

							if ( m_stBotPaths.IsEmpty() || (*m_stBotPaths.GetHeadInfoPointer() != m_iCurrentWaypointIndex))
								m_stBotPaths.Push(m_iCurrentWaypointIndex);

							bFindPath = false;
						}
					}*/

					if (bFindPath)
					{
						if (m_CurrentTask->TaskVector() == Vector(0, 0, 0))
							m_CurrentTask->SetVector(WaypointOrigin(m_iWaypointGoalIndex));

						m_vGoalOrigin.SetVector(m_CurrentTask->TaskVector());

						if (m_iWaypointGoalIndex == m_iCurrentWaypointIndex)
						{
							m_stBotPaths.Push(m_iCurrentWaypointIndex);

							m_bMoveToIsValid = true;

							bPathFound = true;

							//m_fFindPathTime = gpGlobals->time + 1.0f;

							break;
						}

						if ((iPathResult = BotNavigate_AStarAlgo(this, m_iCurrentWaypointIndex, m_iWaypointGoalIndex, false)) < 0)
						{
							if (iPathResult == -1) // No path found
								bTaskFailed = true;
							else if (iPathResult == -2) // Still pending path
							{
								m_CurrentTask->SetFloat(-3);
								break;
							}

							break;
						}
					}
					else
					{
						m_CurrentTask->SetPathInfo(true);
						m_FailedGoals.Destroy();
					}

					if (m_stBotPaths.IsEmpty() || *m_stBotPaths.GetHeadInfoPointer() != m_iCurrentWaypointIndex)
						m_stBotPaths.Push(m_iCurrentWaypointIndex);

					m_bMoveToIsValid = true;

					bPathFound = true;

					if (m_CurrentTask->TaskFloat() == -2)
					{
						// Just find the path and bail out
						bDone = true;
					}
				}
			}
			else
			{
				if (m_bNearestRememberPointVisible && !m_pEnemy && m_bLookingForEnemy)
				{
					m_CurrentLookTask = BOT_LOOK_TASK_FACE_NEAREST_REMEMBER_POS;
				}
				else if (m_pLastEnemy && EntityIsAlive(m_pLastEnemy) && m_fLastSeeEnemyTime + 6.0f > gpGlobals->time)
				{
					m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY;
					m_fSearchEnemyTime = gpGlobals->time + 0.5f;
				}
				else
					m_CurrentLookTask = BOT_LOOK_TASK_NEXT_WAYPOINT;

				if (m_iCurrentWaypointIndex == -1)
				{
					m_CurrentTask->SetPathInfo(false);

					break;
				}

				if (m_iWaypointGoalIndex != m_CurrentTask->TaskInt())
				{
					m_CurrentTask->SetPathInfo(false);

					//bTaskFailed = true;
					break;
				}

				m_iWaypointGoalIndex = m_CurrentTask->TaskInt();

				if (m_iWaypointGoalIndex == -1)
				{
					m_CurrentTask->SetPathInfo(false);
					break;
				}

				if (pTaskEdict && m_iWaypointGoalIndex == m_iCurrentWaypointIndex)
				{
					float fDist = DistanceFrom(EntityOrigin(pTaskEdict));

					if (fDist < WaypointDistance(GetGunPosition(), m_iWaypointGoalIndex))
						/*(fDist < WaypointDistance(GetGunPosition(),m_iCurrentWaypointIndex)) )*/
					{
						bDone = true;
					}
				}

				m_bMoveToIsValid = true;
			}
		}
		break;
		case BOT_TASK_HUMAN_TOWER:

			// Look over this again, seems to be a bit buggy...
		{
			Vector vTowerOrigin = m_CurrentTask->TaskVector();

			edict_t* pNearbyPlayer = nullptr;

			float fDist2d = DistanceFrom(vTowerOrigin, true);

			pNearbyPlayer = PlayerNearVector(vTowerOrigin, 36.0f);

			if (m_CurrentTask->TaskFloat() == 0.0f)
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(8.0f, 10.0f));
			else
			{
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					bDone = true;
					break;
				}
			}

			if (fDist2d > 36.0f)
			{
				SetMoveVector(vTowerOrigin);

				if (fDist2d < 48.0f)
				{
					if (pNearbyPlayer != nullptr && pNearbyPlayer != m_pEdict)
					{
						if (m_fEndJumpTime < gpGlobals->time)
							JumpAndDuck();
					}
				}
			}
			else
			{
				edict_t* pStandingOnPlayer = nullptr;
				StopMoving();

				pStandingOnPlayer = StandingOnPlayer();

				if (pStandingOnPlayer)
				{
					// Within jump distance on next waypoint
					if (m_vMoveToVector.z - pev->origin.z < MAX_JUMP_HEIGHT)
						bDone = true;
					else
						JumpAndDuck();
				}
				else
				{
					edict_t* pPlayerStandingOn = nullptr;
					int iState = m_CurrentTask->TaskInt();

					pPlayerStandingOn = PlayerStandingOnMe();

					if (pPlayerStandingOn)
					{
						// stop ducking
						pev->button &= ~IN_DUCK;

						// state 1, stand and jump
						m_CurrentTask->SetInt(1);
					}
					else if (iState == 1)
					{							// jump
						// stop ducking
						pev->button &= ~IN_DUCK;

						if (m_fEndJumpTime + 0.5f < gpGlobals->time)
							Jump();
						else
							m_CurrentTask->SetInt(0); // assume I jumped, back to ducking
					}
					else
						Duck();
				}
			}
			// old code....->
			/*
			Vector vTowerOrigin = m_CurrentTask->TaskVector();
			int iState = m_CurrentTask->TaskInt();
			// If we haven't initialized
			if ( iState == 0 )
			{
				// See if a player is already there that is crouching
				edict_t *pPlayer = PlayerNearVector(vTowerOrigin,36.0);

				//
				//while ( (pPlayer = UTIL_FindEntityInSphere(pPlayer,m_CurrentTask->TaskVector(),36)) != NULL )
				//{
				//	if ( pPlayer == m_pEdict )
				//		continue;
				//	if ( !*STRING(pPlayer->v.netname) )
				//		continue;
				//	if ( pPlayer->v.flags & FL_CLIENT )
				//	{
				//		if ( pPlayer->v.flags & FL_DUCKING )
				//			break;
				//	}
				//}

				if ( pPlayer && (pPlayer->v.flags & FL_DUCKING) ) // found a player there
				{
					// set int to state 1 telling bot to jump on this player
					m_CurrentTask->SetInt(1);
					m_CurrentTask->SetEdict(pPlayer);
				}
				else
				{
					// set int to state 2 telling bot to crouch & wait.
					m_CurrentTask->SetInt(2);
					m_CurrentTask->SetEdict(NULL);
				}
			}
			else if ( iState == 1 )
			{
				edict_t *pPlayer = m_CurrentTask->TaskEdict();

				if ( pPlayer && pev->groundentity )
				{
						if ( pev->groundentity == pPlayer ) // standing on player
							m_CurrentTask->SetInt(3); // set int to state 3 telling bot to stand & jump up.
						else if ( pev->groundentity->v.flags & FL_CLIENT )
						{
							m_CurrentTask->SetEdict(pev->groundentity);
						}
						else if ( !pev->groundentity || !(pev->groundentity->v.flags & FL_CLIENT))
						{
							SetMoveVector(EntityOrigin(pPlayer)+Vector(0,0,pPlayer->v.size.z + (pev->size.z/2)));
							JumpAndDuck();
						}
						else
							m_CurrentTask->SetInt(0);
						break;
				}
				bTaskFailed = true;
			}
			else if ( iState == 2 )
			{
				edict_t *pPlayer;

				if ( pev->groundentity )
				{
					if ( pev->groundentity->v.flags & FL_CLIENT ) // someone on me, change states
					{
						m_CurrentTask->SetInt(0);
						//m_CurrentTask->SetEdict(pev->groundentity);
						break;
					}
				}

				// Float will determine the time we've been waiting
				if ( m_CurrentTask->TaskFloat() == 0.0 )
					m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(7.0,11.0));

				if ( m_CurrentTask->TaskFloat() > gpGlobals->time )
				{
					Duck();
					StopMoving();

					if ( DistanceFrom(m_CurrentTask->TaskVector()) > 16 )
						SetMoveVector(m_CurrentTask->TaskVector());

					pPlayer = PlayerStandingOnMe();

					if ( pPlayer )
					{
						m_CurrentTask->SetInt(3); // set int to state 3 telling bot to stand and jump
						m_CurrentTask->SetFloat(0); // initialize the time
						break;
					}
				}
				else
					bDone = true; // waited too long
			}
			else if ( iState == 3 )
			{
				// player was standing on me, make sure he's still there!
				if ( m_CurrentTask->TaskEdict() == NULL )
				{
					if ( PlayerStandingOnMe() )
					{
					// is a player standing on me?
					// set state back to state 2

						m_CurrentTask->SetInt(2);
						break;
					}
				}

				// face the player that jumped on me/jumped on
				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

				// Float will determine the time we've trying to get the player
				// to go.
				if ( m_CurrentTask->TaskFloat() == 0.0 )
					m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(4.0,8.0));

				if ( m_CurrentTask->TaskFloat() > gpGlobals->time )
				{
					// stop ducking
					pev->button &= ~IN_DUCK;

					if ( RANDOM_LONG(0,1) )
					{
						if ( m_CurrentTask->TaskEdict() ) // dont duck as it will muck it up
							Jump();
						else//standing on someone, jump as high as possible
							JumpAndDuck();

						if ( m_CurrentTask->TaskEdict() )
							bDone = true;
					}
				}
				else
					bDone = true;
			}	*/
		}

		break;
		case BOT_TASK_MOVE_TO_VECTOR:
		{
			edict_t* pTaskEdict;
			Vector vOrigin;

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			if ((pTaskEdict = m_CurrentTask->TaskEdict()) != nullptr)
			{
				float fDist;
				vOrigin = EntityOrigin(pTaskEdict);

				if ((fDist = (vOrigin - pev->origin).Length2D()) <= pTaskEdict->v.size.Length2D())
				{
					bDone = true;
					break;
				}

				if (fDist < DistanceFrom(m_CurrentTask->TaskVector()))
				{
					bDone = true;
					break;
				}
			}
			else
			{
				vOrigin = m_CurrentTask->TaskVector();

				// if within given range
				if (DistanceFrom(vOrigin) < m_CurrentTask->TaskFloat())
				{
					bDone = true;
					break;
				}
			}

			if ((vOrigin - pev->origin).Length2D() <= 100)
			{
				StopMoving();

				bDone = true;
			}
			else if (HasCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT))
			{
				if (vOrigin.z > pev->origin.z + MAX_JUMP_HEIGHT)
				{
					bTaskFailed = true;
				}

				SetMoveVector(vOrigin);
			}
			else
				bTaskFailed = true;
		}

		break;
		case BOT_TASK_USE_AMMO_DISP:
		{
			// Make marine use an ammo dispenser
			// change weapon after filling one weapon up.
			// hold use to use ammo disp

			edict_t* pAmmoDisp = m_CurrentTask->TaskEdict();
			int iWeaponId;

			// Must have a waypoint path to it or we could
			// be walking into a wall trying to get to it...
			if (m_CurrentTask->HasPath() == false)
			{
				bTaskFailed = true;
				break;
			}

			// ammo disp not defined
			if (pAmmoDisp == nullptr)
			{
				bTaskFailed = false;
				break;
			}

			// no weapon to fill ammo
			if (m_pCurrentWeapon == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			// get current weapon were filling ammo with
			// initially 0.
			if ((iWeaponId = m_CurrentTask->TaskInt()) == 0)
			{
				if (m_iPrimaryWeaponId)
					iWeaponId = m_iPrimaryWeaponId;
				else if (m_iSecondaryWeaponId)
					iWeaponId = m_iSecondaryWeaponId;

				if (iWeaponId)
				{
					m_CurrentTask->SetInt(iWeaponId);

					if (!IsCurrentWeapon(iWeaponId))
					{
						TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, iWeaponId);
						break;
					}
				}
				else
					bDone = true;
			}
			else
			{
				CBotWeapon* pWeapon = m_Weapons.GetWeapon(iWeaponId);

				if (pWeapon == nullptr)
				{
					bTaskFailed = true;
					break;
				}

				// No more ammo to fill
				if (!pWeapon->CanGetMorePrimaryAmmo())
				{
					// change weapon, or finish.
					if (iWeaponId == m_iPrimaryWeaponId)
					{
						iWeaponId = m_iSecondaryWeaponId;

						m_CurrentTask->SetInt(iWeaponId);
						TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, iWeaponId, 0.0f, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
					}
					else
						bDone = true;
				}
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

			float fDistance = (EntityOrigin(pAmmoDisp) - pev->origin).Length2D();//m_CurrentTask->TaskDistanceFrom(m_CurrentTask->TaskVector());

			if (fDistance > pAmmoDisp->v.size.Length2D())
			{
				SetMoveVector(m_CurrentTask->TaskVector());
			}
			else
			{
				StopMoving();
				if (RANDOM_LONG(0, 100) > 1)
				{
					Use();
				}
			}

			/*float fDistance = DistanceFrom(m_CurrentTask->TaskVector());

			int iWeaponId;
			CBotWeapon *pWeapon;

			if ( m_CurrentTask->TaskInt() == 0 ) // haven't chosen weapon yet
			{
				iWeaponId = m_Weapons.GetPrimaryWeaponId();

				if ( iWeaponId != -1 )
				{
					pWeapon = m_Weapons.GetWeapon(iWeaponId);

					if ( pWeapon->CanGetMorePrimaryAmmo() )
					{
						if ( !IsCurrentWeapon(iWeaponId) )
						{
							TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON,NULL,iWeaponId);
							m_CurrentTask->SetInt(iWeaponId);
							break;
						}
					}
				}
			}
			else
			{
				pWeapon = m_Weapons.GetWeapon(iWeaponId);

				iWeaponId = m_CurrentTask->TaskInt();

				if ( pWeapon->OutOfAmmo() )
					TaskToAdd =
			}*/
		}
		break;
		case BOT_TASK_COMBAT_UPGRADE:
		{
			/*
				RESEARCH_ARMOR_ONE = 20,
				RESEARCH_ARMOR_TWO = 21,
				RESEARCH_ARMOR_THREE = 22,
				RESEARCH_WEAPONS_ONE = 23,
				RESEARCH_WEAPONS_TWO = 24,
				RESEARCH_WEAPONS_THREE = 25,
				TURRET_FACTORY_UPGRADE = 26,
				// = 27,
				RESEARCH_JETPACKS = 28,
				RESEARCH_HEAVYARMOR = 29,
				RESEARCH_DISTRESSBEACON = 30,
				// = 31,
				MESSAGE_CANCEL = 32,
				RESEARCH_MOTIONTRACK = 33,
				RESEARCH_PHASETECH = 34,
				RESOURCE_UPGRADE = 35,
				RESEARCH_ELECTRICAL = 36,

				// Buildings
				BUILD_HEAVY = 38,
				BUILD_JETPACK = 39,
				BUILD_INFANTRYPORTAL = 40,
				BUILD_RESOURCES = 41,
				BUILD_TURRET_FACTORY = 43,
				BUILD_ARMSLAB = 45,
				BUILD_PROTOTYPE_LAB = 46,
				// = 47,
				BUILD_ARMORY = 48,
				ARMORY_UPGRADE = 49,
				BUILD_NUKE_PLANT = 50,
				BUILD_OBSERVATORY = 51,
				RESEARCH_HEALTH = 52,

				BUILD_SCAN = 53,
				// = 54
				BUILD_PHASEGATE = 55,
				BUILD_TURRET = 56,
				BUILD_SIEGE = 57,
				BUILD_COMMANDSTATION = 58,

				// Weapons and items
				BUILD_HEALTH = 59,
				BUILD_AMMO = 60,
				BUILD_MINES = 61,
				BUILD_WELDER = 62,
				BUILD_MEDKIT = 63,
				BUILD_SHOTGUN = 64,
				BUILD_HMG = 65,
				BUILD_GRENADE_GUN = 66,
				BUILD_NUKE = 67,

				// Misc
				BUILD_RECYCLE = 69,

				ALIEN_EVOLUTION_ONE = 101,
				ALIEN_EVOLUTION_TWO = 102,
				ALIEN_EVOLUTION_THREE = 103,

				ALIEN_EVOLUTION_SEVEN = 107,
				ALIEN_EVOLUTION_EIGHT = 108,
				ALIEN_EVOLUTION_NINE = 109,
				ALIEN_EVOLUTION_TEN = 110,
				ALIEN_EVOLUTION_ELEVEN = 111,
				ALIEN_EVOLUTION_TWELVE = 112,
							*/

			dataUnconstArray<int> m_iPossibleUpgrades;

			if (IsMarine())
			{
				if (BotWantsCombatItem(BOT_COMBAT_WANT_RESUPPLY) /*&& m_pCurrentWeapon && m_pCurrentWeapon->LowOnAmmo()*/)
				{
					m_iPossibleUpgrades.Add(RESEARCH_RESUPPLY);
				}

				// WEAPONS
				if (!HasUser4Mask(MASK_UPGRADE_1))
				{
					m_iPossibleUpgrades.Add(RESEARCH_WEAPONS_ONE);
				}
				else
				{
					// make sure we only get one of these weapons, the one we want
					if (!HasWeapon(static_cast<int>(NSWeapon::SONIC)) && !HasWeapon(static_cast<int>(NSWeapon::GRENADE_GUN)) && !HasWeapon(static_cast<int>(NSWeapon::HMG)))
						m_iPossibleUpgrades.Add(BUILD_SHOTGUN);
					else
					{
						if (BotWantsCombatItem(BOT_COMBAT_WANT_GRENADE_GUN) && !HasWeapon(static_cast<int>(NSWeapon::GRENADE_GUN)))
							m_iPossibleUpgrades.Add(BUILD_GRENADE_GUN);
						if (BotWantsCombatItem(BOT_COMBAT_WANT_HMG) && !HasWeapon(static_cast<int>(NSWeapon::HMG)))
							m_iPossibleUpgrades.Add(BUILD_HMG);
					}

					if (BotWantsCombatItem(BOT_COMBAT_WANT_WELDER) && !HasWeapon(static_cast<int>(NSWeapon::WELDER)))
						m_iPossibleUpgrades.Add(BUILD_WELDER);

					if (BotWantsCombatItem(BOT_COMBAT_WANT_MINES) && !HasWeapon(static_cast<int>(NSWeapon::MINE)))
						m_iPossibleUpgrades.Add(BUILD_MINES);

					if (!HasUser4Mask(MASK_UPGRADE_2))
					{
						m_iPossibleUpgrades.Add(RESEARCH_WEAPONS_TWO);
					}
					else
					{
						if (!HasUser4Mask(MASK_UPGRADE_3))
						{
							m_iPossibleUpgrades.Add(RESEARCH_WEAPONS_THREE);
						}
					}
				}
				// ARMOR

				// first armor
				if (!HasUser4Mask(MASK_UPGRADE_4))
				{
					m_iPossibleUpgrades.Add(RESEARCH_ARMOR_ONE);
				}
				else
				{
					// second
					if (!HasUser4Mask(MASK_UPGRADE_5))
					{
						m_iPossibleUpgrades.Add(RESEARCH_ARMOR_TWO);
					}
					else
					{
						// want a jetpack
						if (BotWantsCombatItem(BOT_COMBAT_WANT_JETPACK) && !HasJetPack())
						{
							m_iPossibleUpgrades.Add(BUILD_JETPACK);
						}
						// want heavy armor
						else if (BotWantsCombatItem(BOT_COMBAT_WANT_ARMOR) && !HasUser4Mask(MASK_UPGRADE_13))
						{
							m_iPossibleUpgrades.Add(BUILD_HEAVY);
						}
						// third armor research
						else if (!HasUser4Mask(MASK_UPGRADE_6))
						{
							m_iPossibleUpgrades.Add(RESEARCH_ARMOR_THREE);
						}
					}
				}
			}
			else if (IsAlien())
			{
				if (IsSkulk())
				{
					// want to go onos
					if (BotWantsCombatItem(BOT_COMBAT_WANT_ONOS))
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_FIVE); // onos

					else if (BotWantsCombatItem(BOT_COMBAT_WANT_FADE))
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_FOUR); // fade

					else  //( BotWantsCombatItem(BOT_COMBAT_WANT_LERK) )
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_THREE); // lerk

					if (UTIL_SpeciesOnTeam(AVH_USER3_ALIEN_PLAYER2) == 0 || UTIL_SpeciesOnTeam(AVH_USER3_ALIEN_PLAYER2) < static_cast<int>(UTIL_PlayersOnTeam(TEAM_ALIEN) *
						gBotGlobals.m_fGorgeAmount / 2))
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_TWO); //gorge
				}
				else if (IsFade())
				{
					// want to go onos
					if (BotWantsCombatItem(BOT_COMBAT_WANT_ONOS))
					{
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_FIVE); //onos
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_FIVE); // more chance!
					}
				}
				else if (IsGorge())
				{
					if (BotWantsCombatItem(BOT_COMBAT_WANT_LERK))
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_THREE); //lerk
					else
					{
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_FOUR); // fade
						m_iPossibleUpgrades.Add(ALIEN_LIFEFORM_FOUR); // more chance of going fade
					}
				}

				if (!IsSkulk())
				{
					// How do we find out we already have the ability???
					m_iPossibleUpgrades.Add(118); //ability 1

					// leave some room for onos resources
					if (!BotWantsCombatItem(BOT_COMBAT_WANT_ONOS))
						m_iPossibleUpgrades.Add(126); //ability 2
				}

				if (!HasUser4Mask(MASK_UPGRADE_1) && BotWantsCombatItem(BOT_COMBAT_WANT_DEFUP1))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_ONE);// Carapace
				if (!HasUser4Mask(MASK_UPGRADE_2) && BotWantsCombatItem(BOT_COMBAT_WANT_DEFUP2))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_TWO);// Regeneration
				if (!HasUser4Mask(MASK_UPGRADE_3) && BotWantsCombatItem(BOT_COMBAT_WANT_DEFUP3))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_THREE);// Redemption

				if (!HasUser4Mask(MASK_UPGRADE_4) && BotWantsCombatItem(BOT_COMBAT_WANT_MOVUP1))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_SEVEN);// Celerity
				if (!HasUser4Mask(MASK_UPGRADE_5) && BotWantsCombatItem(BOT_COMBAT_WANT_MOVUP2))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_EIGHT);// Adrenaline
				if (!HasUser4Mask(MASK_UPGRADE_6) && BotWantsCombatItem(BOT_COMBAT_WANT_MOVUP3))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_NINE);// Silence

				if (!HasUser4Mask(MASK_UPGRADE_7) && BotWantsCombatItem(BOT_COMBAT_WANT_SENUP1))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_TEN);// Cloaking
				if (!HasUser4Mask(MASK_UPGRADE_8) && BotWantsCombatItem(BOT_COMBAT_WANT_SENUP2))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_ELEVEN);// Pheromones
				if (!HasUser4Mask(MASK_UPGRADE_9) && BotWantsCombatItem(BOT_COMBAT_WANT_SENUP3))
					m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_TWELVE);// Scent of fear
			}

			/*
				MASK_UPGRADE_1 = 8,						// Marine weapons 1, armor, marine basebuildable slot #0
MASK_UPGRADE_2 = 16,					// Marine weapons 2, regen, marine basebuildable slot #1
MASK_UPGRADE_3 = 32,					// Marine weapons 3, redemption, marine basebuildable slot #2
MASK_UPGRADE_4 = 64,					// Marine armor 1, speed, marine basebuildable slot #3
MASK_UPGRADE_5 = 128,					// Marine armor 2, adrenaline, marine basebuildable slot #4
MASK_UPGRADE_6 = 256,					// Marine armor 3, silence, marine basebuildable slot #5
MASK_UPGRADE_7 = 512,					// Marine jetpacks, Cloaking, marine basebuildable slot #6
MASK_UPGRADE_8 = 1024,					// Pheromone, motion-tracking, marine basebuildable slot #7
MASK_UPGRADE_9 = 2048,					// Scent of fear, exoskeleton
*/
/*
if ( !HasUser4Mask(MASK_UPGRADE_1) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_ONE);
if ( !HasUser4Mask(MASK_UPGRADE_2) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_TWO);
if ( !HasUser4Mask(MASK_UPGRADE_3) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_THREE);
if ( !HasUser4Mask(MASK_UPGRADE_4) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_SEVEN);
if ( !HasUser4Mask(MASK_UPGRADE_5) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_EIGHT);
if ( !HasUser4Mask(MASK_UPGRADE_6) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_NINE);
if ( !HasUser4Mask(MASK_UPGRADE_7) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_TEN);
if ( !HasUser4Mask(MASK_UPGRADE_8) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_ELEVEN);
if ( !HasUser4Mask(MASK_UPGRADE_9) )
	m_iPossibleUpgrades.Add(ALIEN_EVOLUTION_TWELVE);

*/
			if (!m_iPossibleUpgrades.IsEmpty())
			{
				Impulse(m_iPossibleUpgrades.Random());
				m_iPossibleUpgrades.Clear();
				bDone = true;
			}
			else
				bTaskFailed = true;
		}
		break;
		case BOT_TASK_WELD_OBJECT:
			// NS only... bring out a welder and 'attack' the
			// object with the welder
		{
			edict_t* pWeld = m_CurrentTask->TaskEdict();

			if (pWeld == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			// not weldable anymore (finished)?
			if (!EntityIsWeldable(pWeld))
				bDone = true;

			if (!bDone)
			{
				if (!HasWeapon(static_cast<int>(NSWeapon::WELDER)))
				{
					//TaskToAdd = CBotTask(BOT_TASK_PICKUP_ITEM,..."weapon_welder"); try looking for a welder
					bTaskFailed = true; // no welder / can't weld
				}
				else if (!IsCurrentWeapon(static_cast<int>(NSWeapon::WELDER)))
				{
					TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, static_cast<int>(NSWeapon::WELDER));
				}
				else
				{
					Vector vOrigin = EntityOrigin(pWeld);

					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

					if (DistanceFrom(vOrigin) < 100)
					{
						//m_vMoveToVector =
						PrimaryAttack();
						StopMoving();
					}
					else
					{
						SetMoveVector(vOrigin);
					}
				}
			}
		}
		break;
		case BOT_TASK_PICKUP_ITEM:
			// walk towards the item to pickup
			// and keep checking to see if its still possible
			// to pick it up.
		{
			if (m_CurrentTask->TaskInt() == 0)
			{
				m_pPickupEntity = m_CurrentTask->TaskEdict();
				m_CurrentTask->SetInt(1);
				m_CurrentTask->SetTimeToComplete(10.0f);
			}

			if (m_pPickupEntity == nullptr)
			{
				bTaskFailed = true;
			}
			else
			{
				if (!CanPickup(m_pPickupEntity))
					bTaskFailed = true;
				else
				{
					/*if ( !FVisible(m_pPickupEntity->v.origin) )
					{
						bTaskFailed = true;
						break;
					}*/

					SetMoveVector(EntityOrigin(m_pPickupEntity));

					if (gBotGlobals.IsMod(MOD_TS))
					{
						if (DistanceFromEdict(m_pPickupEntity) < 64)
							Use();
					}
				}
			}
		}
		break;
		case BOT_TASK_GOTO_FLANK_POSITION:
			break;
		case BOT_TASK_CHANGE_WEAPON:

			// dont let attack enemy task take over this or we are in deadlock
			UpdateCondition(BOT_CONDITION_CANT_SHOOT);

			/*if (gBotGlobals.IsMod(MOD_SVENCOOP))
			{
				if (m_pCurrentWeapon)
				{
					if (IsHoldingMiniGun())//if ( m_pCurrentWeapon->HasWeapon(m_pEdict) && (m_pCurrentWeapon->GetID() == SVEN_WEAPON_MINIGUN) )
					{
						FakeClientCommand(m_pEdict, "drop"); // drop the weapon to change
						break;
					}
				}
			}*/

			if (!SwitchWeapon(m_CurrentTask->TaskInt()))
				bTaskFailed = true;

			bDone = true;//done
			break;
		case BOT_TASK_HEAL_PLAYER:
		{
			if (m_pEnemy || HasCondition(BOT_CONDITION_SEE_ENEMY))
			{
				bTaskFailed = true;
				break;
			}

			edict_t* pPlayer = m_CurrentTask->TaskEdict();

			if (pPlayer == nullptr)
			{
				bTaskFailed = true;
				break;
			}
			if (!EntityIsAlive(pPlayer))
				bDone = true;
			else if (pev->waterlevel > 1 || pPlayer->v.waterlevel > 1)
				bTaskFailed = true;
			else
			{
				switch (gBotGlobals.m_iCurrentMod)
				{
				/*case MOD_TFC:
					{
						if (!HasCondition(BOT_CONDITION_SEE_TASK_EDICT) || pPlayer == m_pEdict)
						{
							bTaskFailed = true;
							break;
						}

						m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

						if (pev->playerclass == TFC_CLASS_MEDIC)
						{
							CBotWeapon* pMedKit = m_Weapons.GetWeapon(TF_WEAPON_MEDIKIT);

							if (!pMedKit)
							{
								bDone = true;
								break;
							}

							if (!IsCurrentWeapon(TF_WEAPON_MEDIKIT))
							{
								TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), NULL, TF_WEAPON_MEDIKIT, 0.0, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
								break;
							}

							if (pPlayer->v.health >= pPlayer->v.max_health * 1.2)
							{
								bDone = true;
								break;
							}
						}
						else if (pev->playerclass == TFC_CLASS_ENGINEER)
						{
							CBotWeapon* pSpanner = m_Weapons.GetWeapon(TF_WEAPON_SPANNER);

							if (!pSpanner)
							{
								bDone = true;
								break;
							}

							if (pSpanner->OutOfAmmo())
							{
								bDone = true;
								break;
							}

							if (!IsCurrentWeapon(TF_WEAPON_SPANNER))
							{
								TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), NULL, TF_WEAPON_SPANNER, 0.0, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
								break;
							}

							if (pPlayer->v.armorvalue >= UTIL_TFC_getMaxArmor(pPlayer))
							{
								bDone = true;
								break;
							}
						}
						else
						{
							bTaskFailed = true;
							break;
						}

						if (DistanceFrom(EntityOrigin(pPlayer)) > 64)
							SetMoveVector(EntityOrigin(pPlayer));
						else
						{
							if (RANDOM_LONG(0, 100) < 50)
								PrimaryAttack();

							StopMoving();

							if (HasCondition(BOT_CONDITION_TASK_EDICT_PAIN))
							{
								// spotted spy
								if (pPlayer->v.team != pev->team && pPlayer->v.playerclass == TFC_CLASS_SPY)
								{
									SawSpy(pPlayer);
								}
							}
						}

						if (pev->groundentity == pPlayer)
							Duck();
					}
					break;
					case MOD_SVENCOOP:
					{
						if (!HasCondition(BOT_CONDITION_SEE_TASK_EDICT) || pPlayer == m_pEdict)
						{
							bTaskFailed = true;
							break;
						}

						m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

						CBotWeapon* pMedKit = m_Weapons.GetWeapon(SVEN_WEAPON_MEDKIT);

						if (!pMedKit || pMedKit->OutOfAmmo())
						{
							bDone = true;
							break;
						}

						if (!IsCurrentWeapon(SVEN_WEAPON_MEDKIT))
						{
							TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), NULL, SVEN_WEAPON_MEDKIT, 0.0, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
							break;
						}

						if (pPlayer->v.health >= pPlayer->v.max_health)
						{
							bDone = true;
							break;
						}

						if (DistanceFrom(EntityOrigin(pPlayer)) > 64)
							SetMoveVector(EntityOrigin(pPlayer));
						else
						{
							if (RANDOM_LONG(0, 100) < 50)
								PrimaryAttack();

							StopMoving();
						}

						if (pev->groundentity == pPlayer)
							Duck();
					}
					break;*/
				case MOD_NS:
					if (pPlayer == m_pEdict)
					{
						if (!IsFade())
						{
							bTaskFailed = true;
							break;
						}
						if (!IsCurrentWeapon(static_cast<int>(NSWeapon::METABOLIZE)))
						{
							if (m_iLastFailedTask == BOT_TASK_CHANGE_WEAPON)
								bTaskFailed = true;
							else
								TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, static_cast<int>(NSWeapon::METABOLIZE), 0.0f, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
						}
						else
						{
							if (pev->health < pev->max_health)
							{
								if (RANDOM_LONG(0, 100) < 50)
									PrimaryAttack();
							}
							else
								bDone = true;
						}
					}
					else
					{
						// if not Gorge or is an enemy...
						if (!IsGorge() || IsEnemy(pPlayer)) {
							bTaskFailed = true;
							break;
						}

						if (!IsCurrentWeapon(static_cast<int>(NSWeapon::HEALINGSPRAY)))
						{
							if (m_iLastFailedTask == BOT_TASK_CHANGE_WEAPON)
								bTaskFailed = true;
							else
								TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, static_cast<int>(NSWeapon::HEALINGSPRAY), 0.0f, Vector(0, 0, 0), m_CurrentTask->TimeToComplete());
						}
						else
						{
							float max_health = pPlayer->v.max_health * 0.95f;

							if (UTIL_EntityIsHive(pPlayer))
								max_health = pPlayer->v.max_health * 0.8f;

							if (pPlayer->v.health < max_health)
							{
								if (NS_AmountOfEnergy() > 45)
								{
									m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

									if (RANDOM_LONG(0, 100) < 50)
										PrimaryAttack();
								}
								else
									m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;
							}
							else
								bDone = true;
						}
					}
					break;
				}
			}
		}
		break;
		case BOT_TASK_WAIT_FOR_RESOURCES:
			// make bot wait until resources in NS >= taskInt
		{
			int iResources = m_CurrentTask->TaskInt();

			edict_t* pStructure = m_CurrentTask->TaskEdict();

			if (pStructure)
			{
				if (pStructure->v.iuser3 == AVH_USER3_HIVE)
				{
					if (!UTIL_CanBuildHive(&pStructure->v))
						//if ( pStructure->v.iuser4 & MASK_BUILDABLE )
					{
						bDone = true;
						break;
					}
				}
				else if (pStructure->v.iuser3 == AVH_USER3_FUNC_RESOURCE)
				{
					if (UTIL_FuncResourceIsOccupied(pStructure))
					{
						bDone = true;
						break;
					}
				}
			}

			if (iResources > 100)
			{
				bTaskFailed = true;
				break;
			}

			if (iResources <= m_iResources)
				bDone = true;
			else
			{
				// look around for enemies
				m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;
				// stay still
				StopMoving();
			}
		}
		break;
		case BOT_TASK_SENSE_ENEMY:
		{
			edict_t* pEnt = nullptr;

			if (m_pEnemy)
			{
				bDone = true;
				break;
			}

			if (!m_CurrentTask->TaskFloat())
			{
				m_CurrentTask->SetFloat(gpGlobals->time + 2.0f);
			}

			while ((pEnt = UTIL_FindEntityInSphere(pEnt, pev->origin, 512)) != nullptr)
			{
				if (pEnt == m_pEdict || pEnt->v.owner == m_pEdict || pEnt->free || !pEnt->v.classname || !*STRING(pEnt->v.classname))
					continue;

				if (pEnt->v.velocity.Length() > 100 || pEnt->v.button & IN_ATTACK)
				{
					if (IsEnemy(pEnt))
					{
						break;
					}
				}
			}

			bDone = m_CurrentTask->TaskFloat() < gpGlobals->time;

			if (pEnt)
			{
				m_Tasks.FinishedCurrentTask();
				AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, 0, pEnt));
				bDone = false;
			}
		}
		break;
		case BOT_TASK_RANGE_ATTACK:
			break;
		case BOT_TASK_NORMAL_ATTACK:

			m_pEnemy = m_CurrentTask->TaskEdict();

			/*if (gBotGlobals.IsMod(MOD_TFC))
			{
				if (m_bHasFlag)
				{
					// only shoot if heading to somewhere (keep running)
					if (m_stBotPaths.IsEmpty())
					{
						bTaskFailed = true;
						break;
					}
				}
			}*/

			if (m_pEnemy == nullptr)
			{
				m_pLastEnemy = nullptr;
				bDone = true;
				break;
			}

			if (!IsEnemy(m_CurrentTask->TaskEdict()))
			{
				/*	if ( m_pEnemy )
					{
						if ( m_pEnemy == m_pElectricEnemy )
							dec_attackElectrified->train(1.0f-(m_pElectricEnemy->v.health/m_pElectricEnemy->v.max_health));
					}*/

				//enemy not alive anymore
				m_pLastEnemy = nullptr;
				m_pEnemy = nullptr;

				bDone = true;

				EnemyDown(m_pEnemy);

				//m_Tasks.RemoveSchedule(BOT_SCHED_RUN_FOR_COVER);
				break;
			}

			if (m_CurrentTask->TaskFloat())
			{
				float fShootTime = m_CurrentTask->TaskFloat();

				StopMoving();

				if (fShootTime < gpGlobals->time)
				{
					bDone = true;
					break;
				}
			}

			// gone into the haze: it goes where it last saw him, and shoots no more (CHANGE 35)
			if (InHaze(m_pEnemy))
				RemoveCondition(BOT_CONDITION_SEE_ENEMY);

			if (HasCondition(BOT_CONDITION_SEE_ENEMY))
			{
				// Do attacking stuff in HERE!!!
				Vector vEnemyOrigin = EntityOrigin(m_pEnemy);

				m_CurrentLookTask = BOT_LOOK_TASK_FACE_ENEMY;

				float fEnemyDist = (vEnemyOrigin - GetGunPosition()).Length();

				m_pLastEnemy = m_pEnemy;
				m_vLastSeeEnemyPosition.SetVector(vEnemyOrigin);

				// a man or a soldier too far off for its gun: on with its order. It stood and looked at one 4200 units away (CHANGE 65)
				if ((m_pEnemy->v.flags & (FL_CLIENT | FL_MONSTER)) != 0 && gBotGlobals.IsMod(MOD_TS) && StratOn() && !IsRoamer() &&
					fight::beyondReach(HandRead().type, fEnemyDist))
				{
					m_pLastEnemy = nullptr;
					m_pEnemy = nullptr;
					bDone = true;
					break;
				}

				// near the edge of the haze it needs a moment longer to be sure of him
				if (gpGlobals->time < m_fFirstSeeEnemyTime + haze::pause(HazeSight(), fEnemyDist))
					break;

				if (m_pCurrentWeapon && m_pCurrentWeapon->IsMelee())
				{
					if (pev->movetype == MOVETYPE_FLY)
					{
						if (RANDOM_LONG(0, 1))
							Jump();
					}
				}

				if (IsUsingTank())
				{
					edict_t* pUsingTank = GetUsingTank();

					if (pUsingTank)
					{
						// just shoot if using tank
						if (RANDOM_LONG(0, 100))
							PrimaryAttack();

						// dont change weapon or anything
						break;
					}
				}

				switch (gBotGlobals.m_iCurrentMod)
				{
				case MOD_NS:
				{
					bool bChangeWeapon = false;

					if (m_pCurrentWeapon == nullptr || m_pCurrentWeapon->HasWeapon(m_pEdict) == false)
					{
						//Get weapon
						bChangeWeapon = true;
					}

					if (!bChangeWeapon)
					{
						if (m_CurrentTask->TaskInt() == 0) // not chosen weapon yet?
						{
							int iWeaponId = m_Weapons.GetBestWeaponId(this, m_pEnemy);

							if (iWeaponId != 0)
							{
								m_CurrentTask->SetInt(iWeaponId);
								bChangeWeapon = true;
							}
							else
							{
								m_iLastFailedWaypoint = m_iPrevWaypointIndex;

								if (WantToFollowEnemy(m_pEnemy))
								{
									int iScheduleId = m_CurrentTask->GetScheduleId();
									m_Tasks.FinishSchedule(iScheduleId);
									AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iScheduleId, m_pEnemy));
									break;
								}
								bTaskFailed = true;

								break;
							}
						}
						else if (m_pCurrentWeapon != nullptr && m_CurrentTask->TaskInt() != m_pCurrentWeapon->GetID())
						{
							bChangeWeapon = true;
						}
						else if (m_pCurrentWeapon != nullptr && !m_pCurrentWeapon->IsMelee() && !m_pCurrentWeapon->CanShootPrimary(m_pEdict, fEnemyDist, m_fDistanceFromWall))
						{
							m_CurrentTask->SetInt(m_Weapons.GetBestWeaponId(this, m_pEnemy));
							bChangeWeapon = true;
						}
					}

					if (bChangeWeapon)
					{
						if (!IsCurrentWeapon(m_CurrentTask->TaskInt()))
						{
							TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, m_CurrentTask->TaskInt());

							break;
						}
					}

					if (m_pCurrentWeapon->IsMelee())
					{
						if (fEnemyDist > pev->size.Length2D())
						{
							SetMoveVector(vEnemyOrigin);
						}
						else
							StopMoving();

						decideJumpDuckStrafe(fEnemyDist, vEnemyOrigin);

						/*
						if ( IsSkulk() )
						{
							float m_fSkillJumpTime = ((float)(MAX_BOT_SKILL-m_Profile.m_iSkill)/MAX_BOT_SKILL)*1.0;

							if ( (m_f2dVelocity > 200.0f) && (fEnemyDist < 400.0f) && (m_fStartJumpTime < gpGlobals->time && (m_fEndJumpTime + 1.0f) < gpGlobals->time) )
							{
								m_fStartJumpTime = gpGlobals->time + 0.5f;
								m_fEndJumpTime = gpGlobals->time + RANDOM_FLOAT(0.75f,1.5f) + m_fSkillJumpTime;;
							}

							if ( (m_fStrafeTime + 0.75f) < gpGlobals->time )
							{
								m_fStrafeTime = gpGlobals->time + (1.0f + RANDOM_FLOAT(m_fSkillJumpTime-0.25f,m_fSkillJumpTime+0.25f));
								m_fStrafeSpeed = (RANDOM_FLOAT(0,2.0f) - 1.0f) * m_fMaxSpeed;
							}
						}*/
					}
					else if (m_pCurrentWeapon->PrimaryInRange(fEnemyDist) == -1)
					{
						// naive "is melee" check
						if (fEnemyDist > m_pCurrentWeapon->PrimMinRange())
						{
							//float fMinRange = m_pCurrentWeapon->PrimMinRange();

							//						m_GoalTasks.Push(CBotTask(BOT_TASK_MOVE_TO_VECTOR,NULL,0,0,EntityOrigin(m_pEnemy)));

							//TaskToAdd = CBotTask(BOT_TASK_FIND_PATH,m_pEnemy);
							SetMoveVector(vEnemyOrigin);
						}
					}
					else if (IsMarine() && HasJetPack())
					{
						if (m_fEndJumpTime + 0.5f < gpGlobals->time)
						{
							m_fStartJumpTime = 0.0f;
							m_fEndJumpTime = gpGlobals->time + RANDOM_FLOAT(1.5f, 3.0f);
						}
					}
					else if (IsLerk())
					{
						if (HasCondition(BOT_CONDITION_SEE_NEXT_WAYPOINT) && m_vMoveToVector.z + 128.0f > pev->origin.z)
						{
							// make sure I got enough energy to actually shoot my enemy!!
							if (NS_AmountOfEnergy() > 40)
								FlapWings();
						}
					}

					if (IsMarine())
					{
						if (!m_pCurrentWeapon->IsMelee())
						{
							if (m_pCurrentWeapon->OutOfAmmo())
							{
								// Ammo all out of current weapon.
								// Find a new weapon to switch to.
								int iChangeWeaponTo;

								if ((iChangeWeaponTo = m_Weapons.GetBestWeaponId(this, m_pEnemy)) != 0)
								{
									TaskToAdd = CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, iChangeWeaponTo);
								}
							}
							else if (m_pCurrentWeapon->NeedToReload())
							{
								RunForCover(vEnemyOrigin);
							}
							else // not melee weapon...
							{
								if (fEnemyDist < 256.0f)
								{
									//------------------
									SetMoveVector(m_vLowestEnemyCostVec);
									// stay away from enemy
									//m_pAvoidEntity = m_pEnemy;
								}
								// let GA handle this
								/*if ( fEnemyDist < 128.0f )
								{
									// stay away from enemy
									m_pAvoidEntity = m_pEnemy;
									//SetMoveVector(((m_vMoveToVector-pev->origin).Normalize() + (pev->origin-vEnemyOrigin).Normalize())*128.0);
								}*/
							}
						}
					}

					//if ( m_fNextAttackTime < gpGlobals->time )
					//{
					/*weapon_data_t pCurWeapon;

					  #ifdef RCBOT_META_BUILD
					  if ( MDLL_GetWeaponData(m_pEdict,&pCurWeapon) )
					  #else
					  if ( GetWeaponData(m_pEdict,&pCurWeapon) )
					  #endif
					  {
					  m_fNextAttackTime = pCurWeapon.m_flNextPrimaryAttack + (m_fReactionTime * (1 - (m_Profile.m_iSkill / 100)));
					  }
					else*/

					pev->button &= ~IN_ATTACK;
					pev->button &= ~IN_ATTACK2;

					if (RANDOM_LONG(0, 100) < 50)
					{
						//	if ( DotProductFromOrigin(&vEnemyOrigin) > 0.8f )
						//	{
								//m_fNextAttackTime = gpGlobals->time + m_fReactionTime;
						PrimaryAttack();
						//	}
					}

					//}
				}
				break;
				case MOD_BUMPERCARS:
					// bump into em!!!

					if (fEnemyDist < REACHABLE_RANGE)
					{
						SetMoveVector(vEnemyOrigin);

						//rendermode 0
						//renderamt 30
						//rendercolor 255 255 255
												//renderfx 19

												// nearby an enemy?
						if (fEnemyDist < 150.0f)
						{
							// Does bot have a bomb?
							if (pev->rendermode == 0 &&
								pev->renderamt == 30.0f &&
								pev->rendercolor == Vector(255, 255, 255) &&
								pev->renderfx == 19)
							{
								// set it off
								if (RANDOM_LONG(0, 1))
									PrimaryAttack();
							}
						}
					}
					else if (m_CurrentTask->HasPath() == false)
					{
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, m_CurrentTask->GetScheduleId(), m_pEnemy, -2, -2));
						m_CurrentTask->SetPathInfo(true);
					}
					else if (m_iWaypointGoalIndex == -1)
					{
						SetMoveVector(vEnemyOrigin);
					}
					else if (m_iCurrentWaypointIndex == m_iWaypointGoalIndex)
					{
						SetMoveVector(vEnemyOrigin);
					}

					break;
				case MOD_TS:
				{
					/*bool bChangeWeapon = false;

					if ( (m_pCurrentWeapon == NULL) || (m_pCurrentWeapon->HasWeapon(m_pEdict)==false)&&(m_pCurrentWeapon->GetID()!=36) )
					{
						//Get weapon
						bChangeWeapon = true;
					}

					// lets say that an int of 0 means not chosen a weapon...
					if ( m_CurrentTask->TaskInt() == 0 ) // not chosen weapon yet?
					{
						bChangeWeapon = true;
					}
					else if ( m_CurrentTask->TaskInt() != m_pCurrentWeapon->GetID() )
					{
						bChangeWeapon = true;
					}

					if ( bChangeWeapon )
					{
						int iWeaponId;

						iWeaponId = m_Weapons.GetBestWeaponId(this,m_pEnemy);

						m_CurrentTask->SetInt(iWeaponId);

						if ( !IsCurrentWeapon(m_CurrentTask->TaskInt()) )
						{
							AddPriorityTask(CBotTask(BOT_TASK_CHANGE_WEAPON,m_CurrentTask->GetScheduleId(),NULL,m_CurrentTask->TaskInt()));

							break;
						}
						else if ( m_pCurrentWeapon && m_pCurrentWeapon->OutOfAmmo() )
						{
							bTaskFailed = true;
							break;
						}
					}
					else if ( !m_pCurrentWeapon || m_pCurrentWeapon->IsMelee() || (m_pCurrentWeapon->GetID() == 36) )
					{*/

					/*
												SetMoveVector(vEnemyOrigin);

												if ( !m_pCurrentWeapon || m_pCurrentWeapon->GetID() == 36 )
												{
													if ( fEnemyDist < 100 )
													{
														if ( RANDOM_LONG(0,100) > 75 )
															Jump();
													}

													if ( fEnemyDist < 72 )
													{
														if ( RANDOM_LONG(0,100) > 90 )
															PrimaryAttack();
														else
														{
															SecondaryAttack();
															pev->button |= IN_USE;
														}
													}
												}

												// low?
												if ( pev->groundentity == m_pEnemy )
													Duck();
												// too high?
												else if ( vEnemyOrigin.z > (pev->origin.z + MAX_JUMP_HEIGHT) )
												{
													bTaskFailed = true;
													break;
												}
												break;
											}*/
											/*else if ( m_pCurrentWeapon->NeedToReload() )
											{
												RunForCover(vEnemyOrigin);

												// battlegrounds, MUST reload, does not do it automatically.
												if ( gBotGlobals.IsMod(MOD_BG) )
													TaskToAdd = CBotTask(BOT_TASK_RELOAD);
											}
											else if ( !m_pCurrentWeapon->CanShootPrimary(m_pEdict,fEnemyDist,m_fDistanceFromWall) )
											{
												int iWeaponId = m_Weapons.GetBestWeaponId(this,m_pEnemy);

												if ( iWeaponId )
												{
													m_CurrentTask->SetInt(m_Weapons.GetBestWeaponId(this,m_pEnemy));
													bChangeWeapon = true;
												}
												else
												{
													m_iLastFailedWaypoint = m_iPrevWaypointIndex;

													if ( WantToFollowEnemy(m_pEnemy) )
													{
														int iScheduleId = m_CurrentTask->GetScheduleId();
														m_Tasks.FinishSchedule(iScheduleId);
														AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,iScheduleId,m_pEnemy));
														break;
													}
													else
														bTaskFailed = true;

													break;
												}
											}
											// let GA do this
											else if ( fEnemyDist < 256.0f )
											{
												//------------------
												SetMoveVector(m_vLowestEnemyCostVec);
												// stay away from enemy
												//m_pAvoidEntity = m_pEnemy;
											}*/

											/*if ( RANDOM_LONG(0,1) )
												PrimaryAttack();*/

					bool bMelee = false;

					float weap_id = 0.0f;
					int iweapid = 0;

					if (m_pCurrentWeapon)
						iweapid = m_pCurrentWeapon->GetID();

					// the stunt decision was learned against TS 3.0's 37 weapon ids, whatever size the weapon tables are
					weap_id = static_cast<float>(iweapid) / 37.0f;

					// a citizen fighting its attacker back fights with its hands, whatever it carries (CHANGE 8)
					if (!m_pCurrentWeapon || (IsRoamer() && !RoamFightsArmed()) || (m_pCurrentWeapon->GetID() == 34 || m_pCurrentWeapon->GetID() == 35 || m_pCurrentWeapon->GetID() == 36 || m_pCurrentWeapon->GetID() == 25))
					{
						/*	if ( fEnemyDist < 100 )
							{
								if ( RANDOM_LONG(0,100) > 75 )
									Jump();
						}*/
						if (!WaypointReachable(pev->origin, EntityOrigin(m_pEnemy), false))// fEnemyDist > 512.0f )
						{
							//------------------
							SetMoveVector(m_vLowestEnemyCostVec);
						}
						else
							SetMoveVector(vEnemyOrigin);

						bMelee = true;

						SetMoveVector(vEnemyOrigin);

						if (fEnemyDist < 256.0f)
							decideJumpDuckStrafe(fEnemyDist, vEnemyOrigin);

						if (fEnemyDist < 72.0f)
						{
							if (RANDOM_LONG(0, 100) > 90)
								PrimaryAttack();
							else
							{
								SecondaryAttack();

								if (!gBotGlobals.IsConfigSettingOn(BOT_CONFIG_TS_DONT_STEAL_WEAPONS))
									Use();
							}
						}
					}

					if (!bMelee)
					{
						dec_stunt->setWeights(m_pTSWeaponSelect, 3, 5);

						std::vector<ga_value> inputs;

						inputs.emplace_back(static_cast<float>(m_iTS_State) / 2);
						inputs.emplace_back(pev->velocity.Length() / m_fMaxSpeed);
						// a monster has no maxspeed (CHANGE 16)
						inputs.emplace_back(m_pEnemy->v.velocity.Length() / (m_pEnemy->v.maxspeed > 0.0f ? m_pEnemy->v.maxspeed : 320.0f));
						inputs.emplace_back(UTIL_YawAngleBetweenOrigin(pev, vEnemyOrigin) / 180);
						inputs.emplace_back(weap_id);

						dec_stunt->input(inputs);
						dec_stunt->execute();

						// replace with perceptron
						if (dec_stunt->fired())
						{
							//m_vLowestEnemyCostVec.
							//SetMoveVector(m_vLowestEnemyCostVec);
							AltButton();
						}

						//float fire;

						//dec_firepercent->setWeights(m_pTSWeaponSelect,8,MAX_WEAPONS);
						//inputs.clear();

						//for ( int j = 0; j < MAX_WEAPONS; j ++ )
						//	inputs.emplace_back((float)(iweapid==j));

						//dec_firepercent->execute();

						/*fire = m_pTSWeaponSelect->get(8+iweapid);//dec_firepercent->getOutput();

						if ( (fire < 0.001f) || (fire > 0.999f) )
							m_pTSWeaponSelect->set(8+iweapid,0.5f);
						*/

						// a Mech with the launcher in hand pulls it, or leaves it, itself (CHANGE 13)
						const bool bMechTrigger = MechFire();

						if (bMechTrigger)
						{
							// pressed or left alone by MechFire
						}
						else if (m_pCurrentWeapon->NeedToReload())
						{
							RunForCover(vEnemyOrigin);
							Reload(); // reload the weapon [APG]RoboCop[CL]
						}
						else if (!AimSettled(fEnemyDist))
						{
							// its view is on the way to him: not yet (CHANGE 62)
						}
						else if (BurstHold(fEnemyDist) && (m_fHoldAttackTime > gpGlobals->time || RANDOM_LONG(0, 100) < 90))
						{
							//	if ( DotProductFromOrigin(&vEnemyOrigin) > 0.8 )
							//	{
							//m_fNextAttackTime = gpGlobals->time + m_fReactionTime;

							//if ( bAttack )
							PrimaryAttack();
							//	}
						}

						if (fEnemyDist < 256.0f)
						{
							//------------------
							SetMoveVector(m_vLowestEnemyCostVec);
						}
						// dont know when we'reout of bullets, so it's random for now
						//	else if ( !RANDOM_LONG(0,10) )
						//	Reload();
							/*else if ( m_pCurrentWeapon->SecondaryInRange(fEnemyDist) && m_pCurrentWeapon->CanShootSecondary() && (RANDOM_LONG(0,100) < 50) )
							{
							SecondaryAttack();
							}*/
					}
				}
				break;
				//case MOD_COUNTERSTRIKE:
				case MOD_RC:
				case MOD_RC2:
					//case MOD_TFC:
					//case MOD_SVENCOOP:
				case MOD_HL_DM:
				case MOD_GEARBOX:
				default:
				{
					bool bChangeWeapon = false;

					/*if (gBotGlobals.IsMod(MOD_TFC) && pev->playerclass == TFC_CLASS_SPY && pev->iuser3 == 1)
					{
						//TaskToAdd = CBotTask(BOT_TASK_TFC_FEIGN_DEATH,m_CurrentTask->GetScheduleId());
						bTaskFailed = true;
						break;
					}*/

					// Check if the current weapon is null or not held by the bot
					if (m_pCurrentWeapon == nullptr || !m_pCurrentWeapon->HasWeapon(m_pEdict)) {
						bChangeWeapon = true;
					}

					// Check if a weapon has not been chosen yet or if the current weapon ID is different
					if (m_pCurrentWeapon == nullptr || m_CurrentTask->TaskInt() == 0 || m_CurrentTask->TaskInt() != m_pCurrentWeapon->GetID()) {
						bChangeWeapon = true;
					}

					else if (m_pCurrentWeapon->IsMelee()) {

						// Handle melee weapon logic
						if (m_pCurrentWeapon->PrimaryInRange(fEnemyDist) != 0) {
							SetMoveVector(vEnemyOrigin);
						}

						if (pev->groundentity == m_pEnemy) {
							Duck();
						}

						else if (vEnemyOrigin.z > pev->origin.z + MAX_JUMP_HEIGHT) {
							bTaskFailed = true;
							break;
						}

						decideJumpDuckStrafe(fEnemyDist, vEnemyOrigin);
					}

					else if (m_pCurrentWeapon->NeedToReload()) {

						// Reload if necessary
						RunForCover(vEnemyOrigin);

						if (gBotGlobals.IsMod(MOD_BG) || gBotGlobals.IsMod(MOD_TS)) {
							TaskToAdd = CBotTask(BOT_TASK_RELOAD);
						}
					}

					else if (!m_pCurrentWeapon->CanShootPrimary(m_pEdict, fEnemyDist, m_fDistanceFromWall)) {

						// Choose the best weapon if the current one can't shoot
						if (int iWeaponId = m_Weapons.GetBestWeaponId(this, m_pEnemy)) {
							m_CurrentTask->SetInt(iWeaponId);
							bChangeWeapon = true;
						}
						else {

							m_iLastFailedWaypoint = m_iPrevWaypointIndex;

							if (WantToFollowEnemy(m_pEnemy)) {
								int iScheduleId = m_CurrentTask->GetScheduleId();
								m_Tasks.FinishSchedule(iScheduleId);
								AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iScheduleId, m_pEnemy));
								break;
							}

							bTaskFailed = true;
							break;
						}
					}

					else if (fEnemyDist < 256.0f) {
						// Handle close enemy logic
						SetMoveVector(m_vLowestEnemyCostVec);
					}

					if (bChangeWeapon) {

						int iWeaponId = m_Weapons.GetBestWeaponId(this, m_pEnemy);

						m_CurrentTask->SetInt(iWeaponId);

						if (!IsCurrentWeapon(m_CurrentTask->TaskInt())) {
							AddPriorityTask(CBotTask(BOT_TASK_CHANGE_WEAPON, m_CurrentTask->GetScheduleId(), nullptr, m_CurrentTask->TaskInt()));
							break;
						}

						if (m_pCurrentWeapon && m_pCurrentWeapon->OutOfAmmo()) {
							bTaskFailed = true;
							break;
						}
					}

					/*bool bIsMinigun = gBotGlobals.IsMod(MOD_SVENCOOP) && m_pCurrentWeapon->GetID() == SVEN_WEAPON_MINIGUN;

					if (bIsMinigun)
					{
						// duck to make minigun better aim
						// must be able to see enemy head or i might duck and
						// lose sight of the enemy
						if (HasCondition(BOT_CONDITION_SEE_ENEMY_HEAD))
						{
							m_fStartDuckTime = gpGlobals->time;
							m_fEndDuckTime = gpGlobals->time + 2.0f;
						}

						StopMoving();

						// also keep it held in for a while
						// to stop it spinning up again
						m_fHoldAttackTime = gpGlobals->time + 2.0f;
					}
					if (gBotGlobals.IsMod(MOD_TFC) && IsCurrentWeapon(TF_WEAPON_AC))
					{
						m_fHoldAttackTime = gpGlobals->time + 1.0f;
					}else */

					int iFirePercent = 75;
					bool bAttack = true;

					if (gBotGlobals.IsMod(MOD_DMC))
					{
						if (m_stBotPaths.IsEmpty() && !WantToFollowEnemy(m_pEnemy))
						{
							int iCoverWpt = WaypointLocations.GetCoverWaypoint(pev->origin, vEnemyOrigin, &m_FailedGoals);

							if (iCoverWpt != -1)
								AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, 0, nullptr, iCoverWpt, -2));
						}

						iFirePercent = 90;
					}
					/*else if (gBotGlobals.IsMod(MOD_TFC))
					{
						if (pev->playerclass == TFC_CLASS_SNIPER)
						{
							if (IsCurrentWeapon(TF_WEAPON_SNIPERRIFLE))
							{
								StopMoving();
								iFirePercent = 93;

								if (m_fFirstSeeEnemyTime + 0.7f > gpGlobals->time)
									iFirePercent = 100;
							}
						}
						else if (pev->playerclass == TFC_CLASS_SPY)
						{
							if (m_pEnemy->v.flags & FL_MONSTER) // probably a sentry
							{
								if (!ThrowingGrenade())
									ThrowGrenade(m_pEnemy, 1);

								if (m_bIsDisguised)
								{
									bAttack = m_fFirstSeeEnemyTime + RANDOM_FLOAT(7.0f, 9.0f) < gpGlobals->time;

									StopMoving();
									m_fEndDuckTime = gpGlobals->time + 1.0f;
								}
							}
							else if (m_bIsDisguised)
							{
								bAttack = fEnemyDist < 200;
							}
						}
					}
					else if (gBotGlobals.IsMod(MOD_SVENCOOP))
					{
						if (IsCurrentWeapon(SVEN_WEAPON_SNIPERRIFLE))
						{
							vector<ga_value> inp;

							inp.emplace_back(pev->health / pev->max_health);
							inp.emplace_back(HasCondition(BOT_CONDITION_SEE_ENEMY_HEAD));
							inp.emplace_back(HasCondition(BOT_CONDITION_SEE_ENEMY_BODY));
							inp.emplace_back(fEnemyDist / 4096);
							inp.emplace_back(pev->velocity.Length() / 320);
							inp.emplace_back(m_pEnemy->v.velocity.Length() / 320);
							inp.emplace_back(m_fFirstSeeEnemyTime + m_fReactionTime * 2 > gpGlobals->time);

							dec_attackElectrified->input(&inp);
							dec_attackElectrified->execute();

							if (dec_attackElectrified->fired())
							{
								if (!m_bZoom)
								{
									SecondaryAttack();
									m_bZoom = true;
								}

								StopMoving();

								//if ( HasCondition(BOT_CONDITION_SEE_ENEMY_HEAD) && HasCondition(BOT_CONDITION_SEE_ENEMY_BODY) )
								//	m_fEndDuckTime = gpGlobals->time + 1.0f;
							}
							else if (m_bZoom)
							{
								SecondaryAttack();
								m_bZoom = true;
							}
						}
					}*/

					if (gBotGlobals.IsMod(MOD_BG) && !m_pCurrentWeapon->IsMelee())
					{
						// crouch if possible for best aim
						m_fEndDuckTime = gpGlobals->time + 2.0f;

						if (m_fFirstSeeEnemyTime + 0.5f < gpGlobals->time)
						{
							if (RANDOM_LONG(0, 1))
								PrimaryAttack();
						}
					}
					else
					{
						if (m_fHoldAttackTime > gpGlobals->time || RANDOM_LONG(0, 100) < iFirePercent)
						{
							//	if ( DotProductFromOrigin(&vEnemyOrigin) > 0.8 )
							//	{
							//m_fNextAttackTime = gpGlobals->time + m_fReactionTime;

							if (bAttack)
							{
								PrimaryAttack();

								m_fNextShootButton = gpGlobals->time + RANDOM_FLOAT(1.0f, 2.0f);
							}
							//	}
						}
						else if (m_pCurrentWeapon->SecondaryInRange(fEnemyDist) && m_pCurrentWeapon->CanShootSecondary() && RANDOM_LONG(0, 100) < 50)
						{
							SecondaryAttack();
						}
					}
				}
				break;
				}
			}
			else
			{
				if (HasSeenEnemy(m_pEnemy)) // Bot has seen this enemy
				{
					Vector vLastEnemyPosition;

					vLastEnemyPosition = m_vLastSeeEnemyPosition.GetVector();

					m_pLastEnemy = m_pEnemy;
					m_fSearchEnemyTime = gpGlobals->time + RANDOM_FLOAT(5.0f, 10.0f);//Use RANDOM_FLOAT instead? [APG]RoboCop[CL]

					RememberPosition(vLastEnemyPosition, m_pEnemy, BOT_REMEMBER_LOST_ENEMY);
					// used to check if enemy has just gone out of FOV
					if (FVisible(vLastEnemyPosition) && !InHaze(m_pEnemy))
					{
						UpdateCondition(BOT_CONDITION_SEE_ENEMY);
						m_CurrentLookTask = BOT_LOOK_TASK_FACE_ENEMY;
					}
					else
					{
						if (!WantToFollowEnemy(m_pEnemy))
						{
							bTaskFailed = true;
						}
						else
						{
							if (DistanceFrom(vLastEnemyPosition) > 100)
							{
								m_Tasks.FinishedCurrentTask();

								int iNewScheduleId = this->m_Tasks.GetNewScheduleId();

								if (!m_Tasks.HasTask(BOT_TASK_SEARCH_FOR_ENEMY))
								{
									if (gBotGlobals.IsNS() && IsMarine() && HasWeapon(static_cast<int>(NSWeapon::MINE)))
										AddPriorityTask(CBotTask(BOT_TASK_DEPLOY_MINES, iNewScheduleId, nullptr, 0, 0, Vector(0, 0, 0), 10.0f));
									else if (IsGorge() && hasWeb())
										AddPriorityTask(CBotTask(BOT_TASK_WEB, iNewScheduleId)); // do a little webbing

									AddPriorityTask(CBotTask(BOT_TASK_SEARCH_FOR_ENEMY, iNewScheduleId, nullptr, 0, RANDOM_FLOAT(3.0f, 6.0f)));
									AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, iNewScheduleId, nullptr, 0, 0, vLastEnemyPosition, RANDOM_FLOAT(10.0f, 20.0f)));
								}
							}
							else
							{
								m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_ENEMY;
								bTaskFailed = true;
								break;
							}
						}

						if (bTaskFailed)
						{
							if (DistanceFrom(vLastEnemyPosition) < 400 && HasWeapon(VALVE_WEAPON_HANDGRENADE))
								TaskToAdd = CBotTask(BOT_TASK_THROW_GRENADE, m_Tasks.GetNewScheduleId(), nullptr, 0, 0, vLastEnemyPosition);
						}
					}
				}
				else
				{
					// what can this bot do now????
					// has been told to attack but has no idea where the enemy is?
					// lets wander off?
					// set bDone to true for now
					//int iNewScheduleId = m_Tasks.GetNewScheduleId();

					/*if ( !m_Tasks.HasTask(BOT_TASK_SEARCH_FOR_ENEMY) )
					{
						AddPriorityTask(CBotTask(BOT_TASK_SEARCH_FOR_ENEMY,iNewScheduleId,NULL,0,RANDOM_FLOAT(3.0f,6.0f)));
						AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH,iNewScheduleId,NULL,0,0,m_vLastSeeEnemyPosition.GetVector(),RANDOM_FLOAT(10.0f,20.0f)));
					}*/

					m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_LAST_ENEMY;

					m_pEnemy = nullptr;
					m_pLastEnemy = nullptr;

					bDone = true;
				}
			}

			break;
		case BOT_TASK_ACCEPT_HEALTH:
		{
			edict_t* pSupplier = m_CurrentTask->TaskEdict();

			if (m_CurrentTask->TaskInt() == 0) // use as initializer
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(1.0f, 2.0f));
				m_CurrentTask->SetInt(pev->health);
			}

			int iPrevHealth = m_CurrentTask->TaskInt();

			if (pev->health > static_cast<float>(iPrevHealth)) // wait a bit longer
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(1.0f, 2.0f));
				m_CurrentTask->SetVector(Vector(1.0f, 0, 0));
				m_CurrentTask->SetInt(pev->health);
			}

			if (pev->health >= pev->max_health || m_CurrentTask->TaskFloat() < gpGlobals->time)
			{
				// got more health
				if (m_CurrentTask->TaskVector().x == 1.0f)
					BotChat(BOT_CHAT_THANKS, pSupplier);

				m_bAcceptHealth = false;
				bDone = true;
			}
			else
			{
				StopMoving();
				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

				/*if (!m_pEnemy && pSupplier)
				{
					if (pSupplier->v.health < pSupplier->v.max_health)
					{
						if (m_pCurrentWeapon && m_pCurrentWeapon->GetID() == SVEN_WEAPON_MEDKIT)
						{
							if (RANDOM_LONG(0, 100) < 10)
								PrimaryAttack();
						}
						else if (HasWeapon(SVEN_WEAPON_MEDKIT) && !m_pCurrentWeapon || m_pCurrentWeapon->GetID() != SVEN_WEAPON_MEDKIT)
						{
							SwitchWeapon(SVEN_WEAPON_MEDKIT);
						}
					}
				}*/
			}
		}
		break;
		case BOT_TASK_WAIT_FOR_ENTITY:
		{
			edict_t* pTaskEdict = m_CurrentTask->TaskEdict();

			if (pTaskEdict != nullptr)
			{
				if (BotFunc_EntityIsMoving(&pTaskEdict->v))
				{
					StopMoving();
					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;
				}
				else
					bDone = true;
			}
			else
				bTaskFailed = true;
		}
		break;
		case BOT_TASK_HIDE:

			Duck();
			StopMoving();

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_CurrentTask->SetInt(1);
			}
			else
			{
				bDone = m_CurrentTask->TaskFloat() < gpGlobals->time;
			}

			break;
		case BOT_TASK_ASSEMBLE_SQUAD:
		{
			m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

			if (gBotGlobals.IsNS())
			{
				if (IsGorge())
				{
					bTaskFailed = true;
					break;
				}
			}

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(4.0f, 6.0f));
				m_CurrentTask->SetInt(1);
			}
			else
			{
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					bDone = true;
					break;
				}
			}

			if (m_stSquad == nullptr)
			{
				// not in squad
				int i;
				edict_t* pEntity;

				dataStack<edict_t*> theTeamList;

				for (i = 1; i <= gpGlobals->maxClients; i++)
				{
					pEntity = INDEXENT(i);

					if (pEntity == nullptr)
						continue;
					if (pEntity == m_pEdict)
						continue;
					if (!EntityIsAlive(pEntity))
						continue;
					if (UTIL_GetTeam(pEntity) != GetTeam())
						continue;

					if (IsInVisibleList(pEntity))
					{
						if (!IsEnemy(pEntity))
						{
							// If a combat map
							if (gBotGlobals.IsNS() && gBotGlobals.IsCombatMap())
							{
								// dont group up with gorges if not a gorge (gorges tend to defend..)
								if (!IsGorge() && pEntity->v.iuser3 == AVH_USER3_ALIEN_PLAYER2)
									continue;
							}

							theTeamList.Push(pEntity);
						}
					}
				}

				if (!theTeamList.IsEmpty())
				{
					// pick best to join

					dataStack <edict_t*> tempStack = theTeamList;
					edict_t* pBest = nullptr;
					float fFactor;
					float fBestFactor = 0;

					while (!tempStack.IsEmpty())
					{
						pEntity = tempStack.ChooseFromStack();

						fFactor = DistanceFromEdict(pEntity);

						if (!pBest || fFactor < fBestFactor)
						{
							pBest = pEntity;
							fBestFactor = fFactor;
						}
					}

					if (pBest != nullptr)
						m_stSquad = gBotGlobals.m_Squads.AddSquadMember(pBest, m_pEdict);

					theTeamList.Destroy();
				}
			}
		}
		break;
		case BOT_TASK_CROUCH:
		{
			// Crouch for a while
			// ...

			Duck();

			if (!m_CurrentTask->TaskInt())
			{
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_CurrentTask->SetInt(1);
			}
			else if (m_CurrentTask->TaskFloat() < gpGlobals->time)
			{
				// fini

				bDone = true;
			}
		}
		break;
		case BOT_TASK_WAIT_FOR_ORDERS:
			// UNUSED - had it in for a while
			// but better to leave bots with no task so they
			// check for buildings to build & weld etc.
			//
			// got an order or no commander anymore, its done
			if (m_bHasOrder || EntityIsCommander(nullptr))
				bDone = true;

			m_CurrentLookTask = BOT_LOOK_TASK_LOOK_AROUND;

			// keep looking for new tasks
			// bLookForNewTasks = true;

			StopMoving();

			break;
		case BOT_TASK_SOLO_RUN:
			break;
		case BOT_TASK_BLINK:
		{
			if (!gBotGlobals.IsConfigSettingOn(BOT_CONFIG_BLINKING))
			{
				bTaskFailed = true;
				break;
			}

			if (IsOnLadder() || !hasBlink())
			{
				bTaskFailed = true;
				break;
			}
			if (m_pCurrentWeapon == nullptr || m_pCurrentWeapon->GetID() != static_cast<int>(NSWeapon::BLINK))
			{
				if (m_iLastFailedTask == BOT_TASK_CHANGE_WEAPON)
				{
					bTaskFailed = true;
					break;
				}

				AddPriorityTask(CBotTask(BOT_TASK_CHANGE_WEAPON, 0, nullptr, static_cast<int>(NSWeapon::BLINK)));

				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

			m_CurrentTask->SetVector(m_vMoveToVector + Vector(0, 0, pev->size.z / 2));

			bDone = DistanceFrom(m_vMoveToVector, true) < std::pow(pev->size.x + pev->size.y, 0.5f) && m_vMoveToVector.z < pev->origin.z;

			//if ( RANDOM_LONG(0,50) )
			PrimaryAttack();

			if (!onGround())
				Duck();
		}
		break;
		case BOT_TASK_BUILD:
			// Might be same as USE, but requires the bot to wait until it is built.
		{
			edict_t* pTaskEdict = m_CurrentTask->TaskEdict();

			//if ( HasCondition(BOT_CONDITION_SEE_TASK_EDICT) )

			if (pTaskEdict == nullptr)
			{
				bTaskFailed = true;
				break;
			}
			//{
			if (EntityIsBuildable(pTaskEdict))
			{
				Vector vPlayer = pev->origin;
				Vector vBuilding = EntityOrigin(pTaskEdict);
				float fDistance = (vBuilding - vPlayer).Length2D();
				float fSize = pTaskEdict->v.size.Length2D();

				m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

				//					float fHealth = m_CurrentTask->TaskFloat();

				if (fDistance < fSize)
				{
					if (RANDOM_LONG(0, 100) > 0)
						Use();

					StopMoving();

					// building not getting built?
					/*if ( fHealth == pTaskEdict->v.health )
					{
						// move closer only if a bit far away
						if ( fDistance > fSize/1.5 )
							SetMoveVector(vBuilding);
					}*/
				}
				else
				{
					SetMoveVector(vBuilding);
				}

				// store previouse building health
				//m_CurrentTask->SetFloat(pTaskEdict->v.health);
			}
			else
				bDone = true;

			//}
		}
		break;
		case BOT_TASK_USE_DOOR_BUTTON:
		{
			edict_t* pDoor = m_CurrentTask->TaskEdict();

			if (pDoor == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			edict_t* pButton = BotFunc_FindNearestButton(pev->origin, &pDoor->v);

			if (pButton != nullptr)
			{
				m_Tasks.FinishedCurrentTask();
				AddPriorityTask(CBotTask(BOT_TASK_USE, m_CurrentTask->GetScheduleId(), pButton));
				AddPriorityTask(CBotTask(BOT_TASK_FIND_PATH, m_CurrentTask->GetScheduleId(), pButton));
			}
			else
			{
				bTaskFailed = true;
				break;
			}
		}
		break;
		case BOT_TASK_USE:   // USE object
		{
			int iState = m_CurrentTask->TaskInt();

			if (iState != -2 && iState != -1 && !m_CurrentTask->HasPath())
			{
				bTaskFailed = true;
				break;
			}

			edict_t* pToUse = m_CurrentTask->TaskEdict();

			if (pToUse == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			if (gBotGlobals.IsMod(MOD_DMC) && pToUse->v.health > 0)
			{
				// shoot it to open it

				m_Tasks.FinishedCurrentTask();
				UpdateCondition(BOT_CONDITION_SEE_ENEMY);
				AddPriorityTask(CBotTask(BOT_TASK_NORMAL_ATTACK, 0, pToUse, 0, gpGlobals->time + 2.0f));
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;
			StopMoving();

			if (iState == 1)
			{
				float fUseTime = m_CurrentTask->TaskVector().x;

				if (fUseTime == 0.0f)
				{
					fUseTime = gpGlobals->time + m_CurrentTask->TaskFloat();

					m_CurrentTask->SetVector(Vector(fUseTime, 0, 0));
				}

				Use();

				if (fUseTime > gpGlobals->time)
				{
					// if its moving (momentary) keep holding it.
					if (!std::strncmp(STRING(pToUse->v.classname), "momentary", 9))// !BotFunc_EntityIsMoving(&pToUse->v) )
					{
						bDone = true;

						if (*STRING(pToUse->v.target))
						{
							edict_t* pDoor = nullptr;

							//if it targets a moving momentary door, keep holding it
							while ((pDoor = UTIL_FindEntityByTargetname(pDoor, STRING(pToUse->v.target))) != nullptr)
							{
								if (BotFunc_EntityIsMoving(&pDoor->v))
								{
									bDone = false;
									break;
								}
							}
						}
					}
				}
				else
					bDone = fUseTime <= gpGlobals->time;
			}
			else
			{
				bool bUse = false;

				if (pToUse)
				{/*
				 if ( !HasCondition(BOT_CONDITION_SEE_TASK_EDICT) )
				 {
				 TaskToAdd =
				 }
					*/
					Vector vEntityOrigin = EntityOrigin(pToUse);

					float fDistance2d = (vEntityOrigin - pev->origin).Length2D();

					if (fDistance2d < 24)
					{
						float fzComp = std::fabs(vEntityOrigin.z - pev->origin.z);

						if (fzComp > MAX_JUMP_HEIGHT)
						{
							bTaskFailed = true;
							break;
						}
					}

					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

					if (iState == -1 || DistanceFrom(vEntityOrigin) < 72)
					{
						if (UTIL_IsFacingEntity(pev, &pToUse->v))
						{
							if (m_CurrentTask->TaskInt() == -1)
							{
								if (RANDOM_LONG(0, 1))
								{
									Use();
									bDone = true;
								}
								break;
							}
							bUse = true;
						}
					}
					else
						SetMoveVector(vEntityOrigin);
				}
				else
					bUse = true;

				if (bUse)
				{
					m_CurrentTask->SetInt(1); // Set int to state 1, using
					Use();
				}
			}
		}
		break;
		case BOT_TASK_USE_HEV_CHARGER:
			// Use an hev charger, hold in the use key if close enough
			// if not move closer to it, if it doesnt have a path set
			// to it then fail the task.
		{
			if (!m_CurrentTask->HasPath())
			{
				bTaskFailed = true;
				break;
			}

			edict_t* pCharger = m_CurrentTask->TaskEdict();

			if (pCharger == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

			// It is done if the HEV charger has no energy left (Found from it's texture frame)
			// or the bot has max armor.
			bDone = pev->armorvalue >= VALVE_MAX_NORMAL_BATTERY || pCharger->v.frame != 0.0f;

			if (bDone == false)
			{
				Vector vOrigin = EntityOrigin(pCharger);

				if (DistanceFrom(vOrigin) > 72)
				{
					SetMoveVector(vOrigin);
				}
				else
				{
					if (RANDOM_LONG(0, 100))
						Use();

					StopMoving();
				}
			}
		}
		break;
		case BOT_TASK_USE_HEALTH_CHARGER:
		{
			if (!m_CurrentTask->HasPath())
			{
				bTaskFailed = true;
				break;
			}

			edict_t* pCharger = m_CurrentTask->TaskEdict();

			if (pCharger == nullptr)
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

			bDone = pev->health >= pev->max_health || pCharger->v.frame != 0.0f;

			if (bDone == false)
			{
				Vector vOrigin = EntityOrigin(pCharger);

				if (RANDOM_LONG(0, 100))
					Use();

				if (DistanceFrom(vOrigin) > 72)
				{
					SetMoveVector(vOrigin);
				}
				else
				{
					if (RANDOM_LONG(0, 100))
						Use();

					StopMoving();
				}
			}
		}
		break;
		case BOT_TASK_DEFEND: // DEFEND object

			if (m_CurrentTask->TaskFloat() == 0.0f)
				m_CurrentTask->SetFloat(gpGlobals->time + RANDOM_FLOAT(20.0f, 80.0f));

			if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				bDone = true;

			if (gBotGlobals.IsMod(MOD_TS))
			{
				if (m_iTS_State != TS_State_Stunt)
					AltButton();
				else
					StopMoving();
			}
			else
				StopMoving();

			break;
		case BOT_TASK_USE_TANK: // like wait except dont look away from tank
		{
			edict_t* pTank = m_CurrentTask->TaskEdict();

			if (pTank != nullptr)
			{
				float fDist;

				fDist = DistanceFromEdict(pTank);

				if (!CanUseTank(pTank))
				{
					bTaskFailed = true;
					break;
				}

				if (!IsUsingTank())
				{
					UpdateCondition(BOT_CONDITION_CANT_SHOOT);

					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_EDICT;

					if (pev->origin.x < pTank->v.absmin.x || pev->origin.x > pTank->v.absmax.x ||
						(pev->origin.y < pTank->v.absmin.y || pev->origin.y > pTank->v.absmax.y) ||
						(pev->origin.z < pTank->v.absmin.z || pev->origin.z > pTank->v.absmax.z))
					{
						SetMoveVector(EntityOrigin(pTank));
					}
					else
					{
						if (UTIL_IsFacingEntity(pev, &pTank->v))
						{
							if (RANDOM_LONG(0, 1))
							{
								Use();
								m_pTank = pTank;
							}
						}
					}
				}
				else
				{
					m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;

					if (m_CurrentTask->TaskInt() == 0)
					{
						pTank = nullptr;

						while ((pTank = UTIL_FindEntityInSphere(pTank, pev->origin, 72)) != nullptr)
						{
							if (std::strcmp("func_tank", STRING(pTank->v.classname)) == 0 ||
								std::strcmp("func_tankmortar", STRING(pTank->v.classname)) == 0 ||
								std::strcmp("func_tankrocket", STRING(pTank->v.classname)) == 0)
							{
								break;
							}
						}

						m_fNextUseTank = m_CurrentTask->TaskFloat() + RANDOM_FLOAT(5.0f, 20.0f);

						if (pTank == nullptr)
						{
							bTaskFailed = true;
							break;
						}

						m_CurrentTask->SetVector(pev->origin + (AbsOrigin(pTank) - pev->origin).Normalize() * 256);

						m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
						m_CurrentTask->SetInt(1);

						// dont use tank again for a while
					}

					StopMoving();

					if (m_CurrentTask->TaskFloat() < gpGlobals->time)
					{
						bDone = true;
						break;
					}
				}
			}
			else
			{
				bTaskFailed = true;
				break;
			}
		}
		break;
		case BOT_TASK_WAIT:
			// stop moving completly...
			// for certain time made when making task

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_CurrentTask->SetInt(1);
			}

			if (m_CurrentTask->TaskFloat() < gpGlobals->time)
			{
				bDone = true;
				break;
			}

			StopMoving();

		break;
		case BOT_TASK_WEB:
		{
			if (!hasWeb() || m_iCurrentWaypointIndex == -1 || m_iPrevWaypointIndex == -1 || m_iCurrentWaypointIndex == m_iPrevWaypointIndex)
			{
				if (m_iLastFailedTask != BOT_TASK_WEB && hasWeb())
				{
					m_iCurrentWaypointIndex = WaypointLocations.NearestWaypoint(pev->origin, REACHABLE_RANGE, m_iPrevWaypointIndex, true, false, true);
					m_iLastFailedTask = BOT_TASK_WEB;
					break;
				}

				bTaskFailed = true;
				break;
			}

			if (m_pCurrentWeapon == nullptr || m_pCurrentWeapon->GetID() != static_cast<int>(NSWeapon::WEBSPINNER))
			{
				if (m_iLastFailedTask == BOT_TASK_CHANGE_WEAPON)
				{
					bTaskFailed = true;
					break;
				}

				AddPriorityTask(CBotTask(BOT_TASK_CHANGE_WEAPON, 0, nullptr, static_cast<int>(NSWeapon::WEBSPINNER)));

				break;
			}

			StopMoving();

			switch (m_CurrentTask->TaskInt())
			{
			case 0:
			{
				Vector wallLeft = CrossProduct((WaypointOrigin(m_iCurrentWaypointIndex) - WaypointOrigin(m_iPrevWaypointIndex)).Normalize(), Vector(0, 0, 1));

				m_CurrentTask->SetVector(pev->origin + wallLeft * 512.0f);

				m_CurrentTask->SetFloat(gpGlobals->time + 1.5f);
				m_CurrentTask->SetInt(1);
			}
			break;
			case 1:
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					Vector wallRight = CrossProduct((WaypointOrigin(m_iCurrentWaypointIndex) - WaypointOrigin(m_iPrevWaypointIndex)).Normalize(), Vector(0, 0, 1));

					PrimaryAttack();

					m_CurrentTask->SetVector(pev->origin - wallRight * 512.0f);

					m_CurrentTask->SetFloat(gpGlobals->time + 1.5f);
					m_CurrentTask->SetInt(2);
				}
				break;
			case 2:
				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					PrimaryAttack();

					bDone = true;
				}
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_FACE_TASK_VECTOR;
		}
		break;
		case BOT_TASK_DEPLOY_MINES:
			if (m_pEnemy != nullptr)
			{
				bDone = true;
				break;
			}

			if (gBotGlobals.IsNS())
			{
				CBotWeapon* pMines = m_Weapons.GetWeapon(static_cast<int>(NSWeapon::MINE));

				if (m_CurrentTask->TaskFloat() == 0.0f)
					m_CurrentTask->SetFloat(gpGlobals->time + 0.5f);

				if (!HasWeapon(static_cast<int>(NSWeapon::MINE)))
				{
					bDone = true;
					break;
				}

				if (pMines->OutOfAmmo())
				{
					bDone = true;
					break;
				}

				if (!pMines->HasWeapon(m_pEdict))
				{
					bDone = true;
					break;
				}

				if (m_pCurrentWeapon == nullptr || m_pCurrentWeapon != pMines)
				{
					if (m_iLastFailedTask == BOT_TASK_CHANGE_WEAPON)
					{
						bTaskFailed = true;
						break;
					}

					AddPriorityTask(CBotTask(BOT_TASK_CHANGE_WEAPON, 0, nullptr, static_cast<int>(NSWeapon::MINE)));

					break;
				}

				m_CurrentLookTask = BOT_LOOK_TASK_FACE_GROUND;

				if (m_CurrentTask->TaskFloat() < gpGlobals->time)
				{
					PrimaryAttack();
					m_CurrentTask->SetFloat(gpGlobals->time + 0.75f);

					if (m_CurrentTask->TaskInt() > 3) // 3 attempts
						bDone = true;

					m_CurrentTask->SetInt(m_CurrentTask->TaskInt() + 1);
				}
				else if (m_CurrentTask->TaskFloat() + 10.0f < gpGlobals->time)
				{
					bTaskFailed = true;
					break;
				}
			}
			else
				bTaskFailed = true;
			break;
		case BOT_TASK_SEARCH_FOR_ENEMY:
			// Stop for some time and look around (use search for enemy look task)
			// if see an enemy then complete.
			if (m_pEnemy || HasCondition(BOT_CONDITION_SEE_ENEMY))
			{
				bTaskFailed = true;
				break;
			}

			m_CurrentLookTask = BOT_LOOK_TASK_SEARCH_FOR_ENEMY;

			StopMoving();

			if (m_CurrentTask->TaskInt() == 0)
			{
				m_CurrentTask->SetFloat(gpGlobals->time + m_CurrentTask->TaskFloat());
				m_fSearchEnemyTime = m_CurrentTask->TaskFloat();
				m_CurrentTask->SetInt(1);
			}
			else
			{
				if (m_CurrentTask->TaskFloat() <= gpGlobals->time)
					bDone = true;
			}

			break;
		case BOT_TASK_TS_OBJECTIVE:
			ObjRunTask(bDone);
			break;
		default:
			break;
		}

		m_CurrentTask = m_Tasks.CurrentTask();

		if (m_CurrentTask) // reliablity check
		{
			// Failed task?
			if (bTaskFailed)
			{
				BotEvent(BOT_EVENT_FAIL_TASK);

				if (m_CurrentTask->Task() == BOT_TASK_FIND_PATH)
				{
					m_iLastFailedWaypoint = -1;
				}

				m_iLastFailedTask = m_CurrentTask->Task();
				m_iLastFailedSchedule = m_CurrentTask->GetScheduleDesc();
				m_fFailedTaskTime = gpGlobals->time;

				bDone = true;
			}

			if (m_CurrentTask->Task() == BOT_TASK_FIND_PATH)
			{
				if (!m_Tasks.NoTasksLeft())
				{
					if (m_CurrentTask->HasPath() == false)
					{
						if (bPathFound)
						{
							m_bMoveToIsValid = true;
						}

						m_CurrentTask->SetPathInfo(bPathFound);
					}
				}
			}

			// Finished Task OK or FAILED?
			if (m_CurrentTask && bDone)
			{
				CBotTask LastTask = *m_CurrentTask;

				BotEvent(BOT_EVENT_COMPLETE_TASK);

				m_iLastFailedTask = BOT_TASK_NONE;

				m_iLastBotTask = m_CurrentTask->Task();

				m_Tasks.FinishedCurrentTask(bTaskFailed); // done

				if (LastTask.Task() == BOT_TASK_NORMAL_ATTACK)
					m_pEnemy = nullptr;
			}
		}

		if (TaskToAdd.Task() != BOT_TASK_NONE)
			AddPriorityTask(TaskToAdd);

		// end TASK CODE
	}
}

bool CBot::CanFly() const
{
	return IsLerk() || (IsMarine() && HasJetPack())
		|| ((gBotGlobals.IsMod(MOD_GEARBOX) && HasWeapon(static_cast<int>(GearboxWeapon::GRAPPLE)))
			|| gBotGlobals.IsMod(MOD_DMC));
}

bool CBot::PrimaryAttack() const
{
	/*if ( HasCondition(BOT_CONDITION_CANT_SHOOT) )
	{
	return false;
	}*/
	// Can't shoot while reloading
	if (pev->button & IN_RELOAD)
		return false;

	// the Mech's launcher is pulled by MechFire alone: no other task presses the trigger on it (CHANGE 13)
	if (m_Mech.wielded == mech::WPN_LAUNCHER && MechPlay())
		return false;

	if (m_pCurrentWeapon && gBotGlobals.IsNS())
	{
		switch (m_pCurrentWeapon->GetID())
		{
			// TODO: Should this not be used as PrimaryAttack? [APG]RoboCop[CL]
			// clamitius (whichbot)
		case static_cast<int>(NSWeapon::LEAP):
			Impulse(ALIEN_ABILITY_LEAP);
			break;
		case static_cast<int>(NSWeapon::BLINK):
			Impulse(ALIEN_ABILITY_BLINK);
			break;
		case static_cast<int>(NSWeapon::CHARGE):
			Impulse(ALIEN_ABILITY_CHARGE);
			break;
		default:
			break;
		}
	}

	pev->button |= IN_ATTACK;

	return true;
}

void CBot::CheckStuck()
{
	const eClimbType iCurrentClimbState = GetClimbType();

	bool bCheckIfStuck = false;

	///////////////
	// Check Stuck

	// Stuck speed not invalid
	if (constexpr float epsilon = 0.00001f; std::abs(gBotGlobals.m_fBotStuckSpeed - -1.0f) > epsilon)
	{
		// check current task incase we dont want to check if stuck
		// i.e. dont want to kill ourselves if gestating in NS like what used to happen O_o
		m_CurrentTask = m_Tasks.CurrentTask();

		bCheckIfStuck = m_fIdealMoveSpeed > 0 && m_bMoveToIsValid && pev->waterlevel < 3 &&
			(!m_CurrentTask || (m_CurrentTask->Task() == BOT_TASK_FIND_PATH || m_CurrentTask->Task() == BOT_TASK_MOVE_TO_VECTOR));

		// a roaming citizen is never killed for standing still: RoamCheckProgress moves it on (CHANGE 8)
		if (IsRoamer())
			bCheckIfStuck = false;

		if (bCheckIfStuck)
		{
			switch (gBotGlobals.m_iCurrentMod)
			{
			case MOD_NS:
				if (IsAlien())
				{
					bCheckIfStuck = !IsGestating();
				}
				else if (IsMarine())
				{
					// If the bot has no task, it might just be waiting for orders
					if (!m_CurrentTask)
					{
						// Check if the entity is not a commander
						bCheckIfStuck = EntityIsCommander(nullptr);
					}
					// If still marked to check, ensure the bot is not digesting
					if (bCheckIfStuck)
					{
						bCheckIfStuck = (pev->flags & MASK_DIGESTING) == 0;
					}
				}
				break;
			default:
				break;
			}
		}
	}

	// Check if bot is REALLY stuck!
	if (bCheckIfStuck)//m_fIdealMoveSpeed > 1.0f )
	{
		// stuck inside something...
		if (pev->pContainingEntity != m_pEdict)
			m_bKill = true;
		// Last non move time not set
		if (m_fLastNoMove == 0.0f)
		{
			if (m_f3dVelocity <= gBotGlobals.m_fBotStuckSpeed)
				m_fLastNoMove = gpGlobals->time;
		}
		else
		{
			// bot already thinks its stuck
			if (m_f3dVelocity > gBotGlobals.m_fBotStuckSpeed)
				m_fLastNoMove = 0.0f;
			else if (m_fLastNoMove + 8.0f < gpGlobals->time)
				// Stuck , non moving for 8 seconds
			{
				// Kill self
				m_fLastNoMove = 0.0f;
				m_bKill = true;
			}
		}
	}
	else
		m_fLastNoMove = 0.0f;

	/////////////////////////
	// STUCK CODE          //
	/////////////////////////
	if (m_fStuckTime == 0.0f)
	{
		// Check if Stuck
		if (pev->waterlevel != 3)
			// not in water
		{
			if (iCurrentClimbState != BOT_CLIMB_NONE)
				// climbing or flying
			{
				// get direction
				const int iLadderDir = GetLadderDir();

				// DONT jump off
				pev->button &= ~IN_JUMP;

				if (iLadderDir == 1)
					// moving up
				{
					// If not moving very fast up the way we are stuck
					if (pev->velocity.z < BOT_STUCK_CLIMB_SPEED)
						m_fStuckTime = gpGlobals->time;
				}
				else if (iLadderDir == -1)
					// going down
				{
					// If not moving very fast down the way we are stuck
					if (pev->velocity.z > -BOT_STUCK_CLIMB_SPEED)
						m_fStuckTime = gpGlobals->time;
				}
			}
			else if (pev->flags & FL_DUCKING)
			{
				// if crouching, we move slower so stuck speed is real slow
				if (m_f2dVelocity < m_fMoveSpeed / 4)
					m_fStuckTime = gpGlobals->time;
			}
			// only stuck if we move less than half speed
			else if (m_f2dVelocity < m_fMoveSpeed / 2)
				m_fStuckTime = gpGlobals->time;
		}
		else
		{
			// swimming
			// moving slow (3d velocity since we are swimming)
			if (m_f3dVelocity < BOT_STUCK_SWIM_SPEED)
			{
				m_fStuckTime = gpGlobals->time;
			}
		}
	}
	else if (m_fStuckTime + 2.0f < gpGlobals->time)
	{
		if (pev->waterlevel == 3)
		{
			TraceResult tr;

			m_fUpTime = gpGlobals->time + RANDOM_FLOAT(2.0f, 3.0f);

			UTIL_TraceLine(GetGunPosition(), GetGunPosition() + Vector(0, 0, 64.0f), ignore_monsters, dont_ignore_glass, m_pEdict, &tr);

			if (tr.flFraction < 1.0f)
				m_fUpSpeed = -m_fMaxSpeed;
			else
				m_fUpSpeed = m_fMaxSpeed;
		}
		else
		{
			/// Bot is STUCK.
			// Climbing.. reset view angle
			if (iCurrentClimbState != BOT_CLIMB_NONE)
			{
				UnSetLadderAngleAndMovement();
			}
			else if (!gBotGlobals.IsMod(MOD_TS) || !StratOn() || (!StratStuckAt(m_pEdict) && DetourStuck() == 0)) // jump (maybe hit an obstacle)
				JumpAndDuck();   // CHANGE 58: never at a building or a vehicle in Strategy

			if (IsSkulk())
				pev->button |= IN_FORWARD; // try walking up a wall if possible.

			m_iLastFailedWaypoint = m_iCurrentWaypointIndex;

			// got stuck trying to go from one waypoint to another
			// find the path we tried to travel and mark it as failed so
			// we don't go there again next time.
			if (m_iCurrentWaypointIndex != -1 && m_iPrevWaypointIndex != -1)
			{
				bool m_bFailPath = true;
				// Has a previous waypoint
				// we can work out the path the bot tried to use.

				if (gBotGlobals.IsNS() && (IsMarine() && m_iOrderType != ORDERTYPE_UNDEFINED))
					m_bFailPath = false;

				if (m_bFailPath)
				{
					// found the path
					PATH* pPath = BotNavigate_FindPathFromTo(m_iPrevWaypointIndex, m_iCurrentWaypointIndex, m_iTeam);

					// add it to failed paths
					if (pPath)
						m_stFailedPaths.AddFailedPath(pPath);
				}
			}

			// remove path info (don't know where we are going now...)
			m_CurrentTask = m_Tasks.CurrentTask();

			if (m_CurrentTask)
				m_CurrentTask->SetPathInfo(false);

			// NOT Strafing?
			if (m_fStrafeTime < gpGlobals->time)
			{
				// wall on the left of me so we'll strafe right for approx 2 seconds
				if (BotCheckWallOnLeft(this))
				{
					m_fStrafeTime = gpGlobals->time + RANDOM_FLOAT(1.5f, 2.5f);
					m_fStrafeSpeed = m_fMaxSpeed; // going right (positive speed)
				}
				// wall on the right so we'll strafe left for approx 2 seconds
				else if (BotCheckWallOnRight(this))
				{
					m_fStrafeTime = gpGlobals->time + RANDOM_FLOAT(1.5f, 2.5f);
					m_fStrafeSpeed = -m_fMaxSpeed; // going left (negative speed)
				}
			}
		}

		// reset stuck time for another check
		m_fStuckTime = 0.0f;
	}
	else if (m_fStuckTime + 1.0f < gpGlobals->time)
	{
		const bool bStrat = iCurrentClimbState == BOT_CLIMB_NONE && gBotGlobals.IsMod(MOD_TS) && StratOn();
		const int iDetour = bStrat ? DetourStuck() : 0;

		if (iDetour == 2 || (bStrat && StratStuckAt(m_pEdict)))
			m_fStuckTime = gpGlobals->time;   // the other way round now (CHANGE 58, 64)
		else
		{
			if (iCurrentClimbState == BOT_CLIMB_NONE && iDetour == 0)
				JumpAndDuck();

			gotStuck();
		}
	}
	else
	{
		if (pev->waterlevel == 3)
			// swimming
		{
			// we're going faster than stuck speed, reset stuck time
			if (m_f3dVelocity >= BOT_STUCK_SWIM_SPEED)
			{
				m_fStuckTime = 0.0f;
			}
		}
		else if (iCurrentClimbState != BOT_CLIMB_NONE)
			// climbing or flying
		{
			const int iLadderDir = GetLadderDir();

			if (iLadderDir == 1)
				// going up
			{
				// we're going faster than stuck speed, reset stuck time.
				if (pev->velocity.z >= BOT_STUCK_CLIMB_SPEED)
					m_fStuckTime = 0.0f;
			}
			else if (iLadderDir == -1)
				// going down
			{
				// we're going faster than stuck speed, reset stuck time..
				if (pev->velocity.z <= -BOT_STUCK_CLIMB_SPEED)
					m_fStuckTime = 0.0f;
			}
		}
		else if (pev->flags & FL_DUCKING)
		{
			// we're going faster than stuck speed, reset stuck time...
			if (m_f2dVelocity >= m_fMoveSpeed / 4)
				m_fStuckTime = 0.0f;
		}
		else if (m_f2dVelocity >= m_fMoveSpeed / 2)
			m_fStuckTime = 0.0f;
	}
	//}

	// END STUCK CODE
	/////////////////////////
}

void CBotReputation::printRep(const CBot* forBot, edict_t* pPrintTo) const
{
	const CClient* pClient = gBotGlobals.m_Clients.GetClientByRepId(m_iPlayerRepId);
	const char* szName = STRING(pClient->GetPlayer()->v.netname);
	char* szBotName = forBot->m_szBotName;

	switch (m_iRep)
	{
	case 0:
		BotMessage(pPrintTo, 0, "%s really hates %s (%d)", szBotName, szName, m_iRep);
		break;
	case 1:
		BotMessage(pPrintTo, 0, "%s hates %s (%d)", szBotName, szName, m_iRep);
		break;
	case 2:
		BotMessage(pPrintTo, 0, "%s kind of hates %s (%d)", szBotName, szName, m_iRep);
		break;
	case 3:
		BotMessage(pPrintTo, 0, "%s doesn't like %s (%d)", szBotName, szName, m_iRep);
		break;
	case 4:
	case 5:
	case 6:
		BotMessage(pPrintTo, 0, "%s likes %s (%d)", szBotName, szName, m_iRep);
		break;
	case 7:
		BotMessage(pPrintTo, 0, "%s really likes %s (%d)", szBotName, szName, m_iRep);
		break;
	case 8:
		BotMessage(pPrintTo, 0, "%s loves %s (%d)", szBotName, szName, m_iRep);
		break;
	case 9:
		BotMessage(pPrintTo, 0, "%s really loves %s (%d)", szBotName, szName, m_iRep);
		break;
	case 10:
		BotMessage(pPrintTo, 0, "%s LURRVESS %s !!! (%d)", szBotName, szName, m_iRep);
		break;
	}
}

void CBot::UseTank(edict_t* pTank)
{
	const int iSchedId = m_Tasks.GetNewScheduleId();

	m_pTank = pTank;

	AddPriorityTask(CBotTask(BOT_TASK_USE_TANK, iSchedId, pTank, 0, RANDOM_FLOAT(12.0f, 22.0f)));

	//	CBotTask Tasks[] =
	//	{
	//		CBotTask(BOT_TASK_USE,0,pTank,-2),
	//	};

	m_Tasks.GiveSchedIdDescription(iSchedId, BOT_SCHED_USE_TANK);
}

bool CBot::IsUsingTank() const
{
	if (m_pTank)
	{
		if (std::strcmp(STRING(m_pTank->v.netname), STRING(m_pEdict->v.netname)) == 0)
		{
			return true;
		}
	}

	return false;
}

void CBot::workEnemyCosts(edict_t* pEntity, const Vector& vOrigin, const float fDistance)
{
	if (m_fNextWorkRangeCosts > gpGlobals->time)
		return;

	if (fDistance > 768.0f)
		return;

	//Vector lowest;
	constexpr int mid = BOT_COST_BUCKETS / 2;
	int enemyState;

	if (isInAnimate(pEntity))
		enemyState = 2;
	else if (IsEnemy(pEntity))
		enemyState = 1;
	else
	{
		const char* szClassname = const_cast<char*>(STRING(pEntity->v.classname));
		// grenade
		if ((pEntity->v.deadflag != DEAD_NO && std::strcmp(szClassname, "monster_robogrunt") == 0) ||
			UTIL_IsGrenadeRocket(pEntity))
			enemyState = 3;
		else if (EntityIsAlive(pEntity))
			enemyState = 0;
		else
			enemyState = 2; // inanimate
	}

	// Each spot by its own distance to the thing: all got the same number, the bot's, so the lowest was always the first. The costs only grow, so the
	// lowest is looked for anew. And a spot lies at the bot's height: its height was added twice (CHANGE 56, after v1.51b14)
	const float fWeight = m_GASurvival->get(enemyState) * (pEntity->v.size.Length() / pev->size.Length());

	m_fLowestEnemyCost = 99999.0f;

	for (int x = 0; x < BOT_COST_BUCKETS; x++)
	{
		const int posx = x - mid;

		for (int y = 0; y < BOT_COST_BUCKETS; y++)
		{
			const int posy = y - mid;

			const Vector pos(static_cast<float>(posx) * BOT_COST_RANGE, static_cast<float>(posy) * BOT_COST_RANGE, 0.0f);
			const float fX = pev->origin.x + pos.x - vOrigin.x, fY = pev->origin.y + pos.y - vOrigin.y;
			const float fCost = fRangeCosts[x][y] + fWeight / std::max(fX * fX + fY * fY, 1.0f);

			fRangeCosts[x][y] = fCost;

			if (fCost < m_fLowestEnemyCost)
			{
				m_fLowestEnemyCost = fCost;
				m_vLowestEnemyCostVec = pev->origin + pos;
			}
		}
	}
}

void CBot::decideJumpDuckStrafe(const float fEnemyDist, const Vector& vEnemyOrigin)
{
	std::vector<ga_value> inputs;

	dec_jump->setWeights(m_pPersonalGAVals, 0, 5);
	dec_duck->setWeights(m_pPersonalGAVals, 5, 5);
	dec_strafe->setWeights(m_pPersonalGAVals, 10, 5);

	inputs.emplace_back(pev->velocity.Length() / pev->size.Length());
	inputs.emplace_back(fEnemyDist * 0.01f);
	inputs.emplace_back((vEnemyOrigin.z - pev->origin.z) * 0.1f);
	//inputs.emplace_back(pev->size.Length());
	if (m_pEnemy)
		inputs.emplace_back(pev->size.Length() / m_pEnemy->v.size.Length());
	else
		inputs.emplace_back(1);

	inputs.emplace_back(pev->flags & FL_ONGROUND && pev->movetype == MOVETYPE_WALK);

	dec_jump->input(inputs);
	dec_duck->input(inputs);
	dec_strafe->input(inputs);

	dec_jump->execute();
	dec_duck->execute();
	dec_strafe->execute();

	if (dec_jump->fired())
		Jump();
	if (dec_duck->fired())
		JumpAndDuck(); // try this
	//		Duck();
	if (m_fStrafeTime + 0.75f < gpGlobals->time)
	{
		const float fout = dec_strafe->getOutput();

		if (fout >= 0.75f || fout <= 0.25f)
			m_fStrafeSpeed = fout * m_fMaxSpeed;
	}

	inputs.clear();

	m_bUsedMelee = true;
}

bool CBot::hasWeb() const
{
	return m_Weapons.HasWeapon(m_pEdict, static_cast<int>(NSWeapon::WEBSPINNER));
}

bool CBot::isInAnimate(const edict_t* pEntity)
{
	return (pEntity->v.flags & (FL_WORLDBRUSH | FL_DORMANT | FL_KILLME)) > 0;
}

bool CBot::isFriendly(const edict_t* pEntity) const
{
	if (pEntity->v.team == m_pEdict->v.team)
		return true;

	if (pEntity->v.team == 0 && pEntity->v.health > 0)
		return true;

	return false;
}

void CBot::clearEnemyCosts()
{
	std::memset(fRangeCosts, 0, sizeof(float) * (BOT_COST_BUCKETS * BOT_COST_BUCKETS));

	m_fLowestEnemyCost = 99999.0f;
	m_vLowestEnemyCostVec = pev->origin;

	// Find an enemy
	if (WantToFindEnemy())
	{
		// we can find an enemy...
		edict_t* pOldEnemy = m_pEnemy;
		m_pEnemy = FindEnemy();

		if (pOldEnemy != m_pEnemy)
		{
			if (pOldEnemy)
				EnemyDown(pOldEnemy);
			if (m_pEnemy)
				EnemyFound(m_pEnemy);
		}
	}
	else
		m_pEnemy = nullptr;
}