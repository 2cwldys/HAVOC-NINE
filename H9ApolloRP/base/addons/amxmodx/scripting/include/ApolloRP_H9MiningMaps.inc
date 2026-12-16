/*
 * ApolloRP_H9MiningMaps.inc -- H9: whether a map is a mining map, where anyone may fight anyone without the law minding it (docs\ARP_WANTED.txt, MINING MAPS).
 *
 * A map is a mining map when its name fits a line of configs\arp\mining_maps.ini (one map's name a line, * for any letters, letter case does not matter,
 * ; a comment), read once a map, the first time it is asked. With arp_h9_mining_ffa 1 a mining map is FREE FOR ALL (h9_mining_ffa):
 *   ARP_H9Wanted puts no bounty on a player for hurting or killing anybody there, a player or a bot of any side, a Proletarian, a citizen or a salesman of
 *     msscript's or a soldier of msscript's, and lifts the two rules that keep a player from hurting another: friends' sides, and a prisoner in custody;
 *   ARP_H9Ranks costs nobody reputation or a rank for an innocent there, but a member of a side arp_h9_mining_ffa_ranks names (stock "msr": the Republic).
 * A kill or a blow within one side (the Republic, the Insurrection, or one faction of players; the Proletarians are none) keeps its rules there with
 * arp_h9_mining_ffa_teamkill 1 (stock): the bounty with the own side and the question whether the victim forgives it (arp_h9_forgive), as on any other map.
 * Contraband, searches, fines, theft, robbery and break-ins are what they are everywhere.
 * The one check of every plugin that asks: ARP_H9Wanted and ARP_H9Ranks. ARP_H9Wanted makes the three cvars; without it no map is free for all.
 */

#if defined _ApolloRP_H9MiningMaps_included
	#endinput
#endif

#define _ApolloRP_H9MiningMaps_included

#include <amxmodx>
#include <amxmisc>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Vacuum>

#define H9MINEMAP_LIST 64

stock g_H9MineMapPat[H9MINEMAP_LIST][H9VAC_LEN]
stock g_H9MineMapNum
stock bool:g_H9MineMapRead
stock g_H9MineMapThis = -1   // this map: -1 not asked yet, 0 not a mining map, 1 one

// whether configs\arp\mining_maps.ini has the map
stock bool:h9_mining_listed(const map[])
{
	if(!g_H9MineMapRead)
	{
		g_H9MineMapRead = true
		new path[160],line[128]
		get_configsdir(path,charsmax(path))
		add(path,charsmax(path),"/arp/mining_maps.ini")
		new f = fopen(path,"rt")
		if(f)
		{
			while(!feof(f) && g_H9MineMapNum < H9MINEMAP_LIST)
			{
				line[0] = 0
				fgets(f,line,charsmax(line))
				new cut = contain(line,";")
				if(cut != -1)
					line[cut] = 0
				trim(line)
				if(line[0])
				{
					new rest[8]
					parse(line,g_H9MineMapPat[g_H9MineMapNum],H9VAC_LEN - 1,rest,charsmax(rest))
					g_H9MineMapNum++
				}
			}
			fclose(f)
		}
	}

	if(!map[0])
		return false

	for(new i;i < g_H9MineMapNum;i++)
		if(h9_vacuum_fits(g_H9MineMapPat[i],map))
			return true

	return false
}

// whether this map is a mining map, whatever arp_h9_mining_ffa is
stock bool:h9_mining_map()
{
	if(g_H9MineMapThis < 0)
	{
		new map[64]
		get_mapname(map,charsmax(map))
		g_H9MineMapThis = h9_mining_listed(map) ? 1 : 0
	}

	return g_H9MineMapThis == 1
}

// whether this map is free for all: arp_h9_mining_ffa 1 and a mining map
stock bool:h9_mining_ffa()
	return get_cvar_num("arp_h9_mining_ffa") >= 1 && h9_mining_map()

// whether a blow or a kill between two sides is free here: a mining map that is free for all, and not one side with arp_h9_mining_ffa_teamkill 1.
// A side as ARP_H9_SideOf gives it; the Proletarians (and no side) are never one side with anybody
stock bool:h9_mining_free(side_by,side_victim)
{
	if(!h9_mining_ffa())
		return false

	new bool:team = side_by == side_victim && (side_by == ARP_H9_TEAM_MSR || side_by == ARP_H9_TEAM_INSURRECTION || side_by > ARP_H9_SIDE_BASE)

	return !team || get_cvar_num("arp_h9_mining_ffa_teamkill") < 1
}

// whether a member of the side still pays for an innocent on a mining map: arp_h9_mining_ffa_ranks names it (msr, ins, f). Off a free mining map, always
stock bool:h9_mining_ranks_keep(side)
{
	if(!h9_mining_ffa())
		return true

	new list[64],word[16],pos
	get_cvar_string("arp_h9_mining_ffa_ranks",list,charsmax(list))
	replace_all(list,charsmax(list),","," ")
	while((pos = argparse(list,pos,word,charsmax(word))) != -1)
	{
		if((equali(word,"msr") && side == ARP_H9_TEAM_MSR) || (equali(word,"ins") && side == ARP_H9_TEAM_INSURRECTION) || (equali(word,"f") && side > ARP_H9_SIDE_BASE))
			return true
	}

	return false
}
