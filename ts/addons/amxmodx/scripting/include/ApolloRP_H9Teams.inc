/*
 * ApolloRP_H9Teams.inc -- H9: the teams of Apollo RP's team play (arp_teamplay, docs\APOLLO_RP.txt, 10).
 *
 * With arp_teamplay 1 a roleplay map plays on The Specialists' team rules with three teams, and a player's team follows his job:
 *
 *   1  Middle Sea Republic  a job with the police letter (arp_police_access), the medical letter (arp_medical_access) or g      blue
 *   2  Insurrection         a job with a letter of arp_h9_insurgent_access                                                       red
 *   3  Proletarians         every other job, Unemployed included                                                                 yellow
 *   4  Factions             a member of a player-made faction whose job is none of the first two's (arp_h9_factions)             green
 *
 * Team 4 is there only with arp_h9_factions 1 as the map loads (ARP_H9_TeamCount). All player-made factions share it (docs\ARP_FACTIONS.txt): what
 * tells them apart is the SIDE, 1 to 3 as the team, ARP_H9_SIDE_BASE + the faction's number for a member on team 4.
 *
 * The numbers are the places of the teams in the map's mp_teamlist (Middle Sea Republic;Insurrection;Proletarians), so they are TS's own
 * team numbers too: jointeam 1 to 3, the order of the scoreboard's groups and, in the client, the colour of the team: the client colours a
 * team by its number (GetClientColor in cl_dll death.cpp: 1 blue, 2 red, 3 yellow, 4 green, 0 yellow, 5 and up grey), in the scoreboard, in
 * chat names, the kill feed, the name of the player aimed at and the spectator HUD. The match maps' own list has the Middle Sea Republic
 * and the Insurrectionists at 1 and 2, so the first two teams are the same slots on every H9 map. ARP_Core holds the one function that maps
 * a job's access letters to a team (H9_TeamOfAccess) and the one table of the names (g_H9TeamNames); ARP_TS puts a player on his team and
 * keeps him there.
 *
 * The players move on his job. A change of the source of the answer (a player who joins a team as a game mechanic) is a change of
 * ARP_Core's H9_PlayerTeam alone: ARP_TS asks ARP_H9_TeamOf and nothing else.
 */

#if defined _ApolloRP_H9Teams_included
	#endinput
#endif

#define _ApolloRP_H9Teams_included

#include <amxmodx>
#include <ApolloRP_H9Cfg>

// no team: team play is off or has not been found running yet on this map (ARP_H9_TeamOf answers this), or a player whose job gives him none
#define ARP_H9_TEAM_NONE 0
#define ARP_H9_TEAM_FIRST 1
#define ARP_H9_TEAM_MSR 1
#define ARP_H9_TEAM_INSURRECTION 2
#define ARP_H9_TEAM_PROLETARIAN 3
#define ARP_H9_TEAMS 3
#define ARP_H9_TEAM_FACTIONS 4
#define ARP_H9_SIDE_BASE 100

// What a rank of a player-made faction may do. Its leader may do all of it.
#define FACTION_INVITE 1
#define FACTION_PEOPLE 2     // promote, demote and dismiss who stands below
#define FACTION_BANK 4       // take money out of the faction's bank
#define FACTION_SHIPS 8      // use the ships whose crew the faction is in
#define FACTION_TOWN 16      // the leader's rooms of a town the faction holds
#define FACTION_ALL 31
#define FACTION_RIGHTS 5

// The team a player is on by ARP's rule: 1 Middle Sea Republic, 2 Insurrection, 3 Proletarians; 0 while arp_teamplay is 0 or team play has not been
// found running on the map (ARP_TS checks that TS reports the three teams before it moves anybody). From the access letters of his job
// (personal letters an admin gave him count as the plaque's affiliation line counts them). A bot has no job: its answer is its team field,
// which the plugin that runs it sets (tsrp_roambots: 3 a citizen, 2 an insurgent citizen, 1 a guard of the Republic once there are any), 0 when it has none.
native ARP_H9_TeamOf(id)

// How many teams the map has: 3, or 4 with player-made factions
native ARP_H9_TeamCount()

// The side a player stands on: 1 to 3 as his team, ARP_H9_SIDE_BASE + the number of his faction on team 4, 0 without team play. Two players are on one side when it is the same number.
native ARP_H9_SideOf(id)

// What two sides are to each other (the tab Relations of the faction window, docs\ARP_FACTIONS.txt), sides as ARP_H9_SideOf gives them: H9_REL_*. Neutral for the same side twice, the
// Proletarians, no side, and while the relations are off. It reads a table in memory; who needs it for each entity of each frame keeps the answer for a second.
#define H9_REL_WAR (-1)
#define H9_REL_NEUTRAL 0
#define H9_REL_FRIENDS 1
native ARP_H9_Relation(sideA,sideB)

// 1 only for friends, the same as ARP_H9_Relation(sideA,sideB) == H9_REL_FRIENDS
native ARP_H9_Allied(sideA,sideB)

// How the core asks ARP_H9Factions: return H9_RELASK_* (a forward hands on the largest answer, so none is below 0)
#define H9_RELASK_NEUTRAL 0
#define H9_RELASK_FRIENDS 1
#define H9_RELASK_WAR 2
forward ARP_H9_RelationAsk(sideA,sideB)

// The number of the player-made faction he is a member of, whatever his job and with or without team play; 0 for none. The rights of his rank (FACTION_*).
native ARP_H9_FactionOf(id)
native ARP_H9_FactionRights(id)

// ARP_H9Factions tells the core about a member (num 0: of none now); nobody else does
native ARP_H9_FactionSet(id,num,rights)

// The name of his rank in it and what the rank pays on payday out of the faction's bank, told by ARP_H9Factions after every ARP_H9_FactionSet with a faction and after
// every change of either; nobody else does
native ARP_H9_FactionRank(id,const rank[],pay)

// hide 1: on his plaque only members of his faction read it and his rank, everybody else his job and its side; 0: everybody does. Told by ARP_H9Factions with every
// ARP_H9_FactionRank; nobody else does. A faction of none forgets it.
native ARP_H9_FactionHide(id,hide)

// What a player is, as others read it: "Officer, Iron Wolves" for a member whose job is neither the Republic's nor the Insurrection's, else the name of his job ("" without
// one). 1: it is the rank. name: 64 cells.
native ARP_H9_JobShown(id,name[],len)

// What his rank pays on payday, 0 while his job is shown and not the rank
native ARP_H9_RankPay(id)

// The title of the faction with this number: its length, 0 when there is none (dissolved, or the factions are off). The core asks ARP_H9Factions with the forward.
native ARP_H9_FactionTitle(num,title[],len)
forward ARP_H9_FactionAsk(num,title[],len)

// The name of a team, as the map's mp_teamlist and TS's scoreboard spell it: "Middle Sea Republic", "Insurrection", "Proletarians", "Factions".
// Returns how many characters were written, 0 for a number that is no team.
native ARP_H9_TeamName(team,name[],len)

// Called once whenever ARP has placed a real player on a team: the first time after he joins (oldteam 0, whether TS already had him on the team
// his job gives him or ARP has just moved him there), and after every move to another team (oldteam is the team ARP last put him on, the one he
// left). TS takes a player who changes team out of play for its respawn time and respawns him, so the forward comes while he is still waiting
// for it. Never called for a bot.
forward ARP_H9_TeamChanged(id,oldteam,newteam)

// The number the map's own mapconfig (mapconfigs\<map>.cfg, which the server runs once the map is up) gives a cvar, by the last line that sets it, as ts_matchmode reads
// mp_teamplay from it before the world spawns; def when there is no such file or it does not set the cvar.
stock h9_mapcfg_num(const name[],def)
{
	new Map[64],Path[96]
	get_mapname(Map,charsmax(Map))
	formatex(Path,charsmax(Path),"mapconfigs/%s.cfg",Map)

	new File = fopen(Path,"rt",true)
	if(!File)
		return def

	new Line[160],Key[48],Value[16],Found = def
	while(!feof(File))
	{
		Line[0] = 0
		fgets(File,Line,charsmax(Line))
		trim(Line)
		if(!Line[0] || (Line[0] == '/' && Line[1] == '/'))
			continue

		Key[0] = 0
		Value[0] = 0
		parse(Line,Key,charsmax(Key),Value,charsmax(Value))
		if(equali(Key,name) && Value[0])
			Found = str_to_num(Value)
	}
	fclose(File)

	return Found
}

// Whether the switch arp_teamplay is 1 for the map that is loading, read from the files the server runs only after the plugins' precache: arp.cfg, then
// a line in the map's own mapconfig, which has the last word. 0 when neither names it, and while arp_h9 is 0.
stock bool:h9_teams_requested()
	return !h9_all_off() && h9_mapcfg_num("arp_teamplay",h9_cfg_num("arp_teamplay",0)) != 0
