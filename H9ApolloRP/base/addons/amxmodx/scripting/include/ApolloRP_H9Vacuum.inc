/*
 * ApolloRP_H9Vacuum.inc -- H9: whether a map is a vacuum map, where a player without a space suit chokes (ARP_Uniforms, docs\ARP_UNIFORMS.txt, 12).
 *
 * A map is a vacuum map while arp_h9_spacesuit is 1 and its name begins with arp_h9_vacuum_prefix (stock "adv_space_") or fits a line of
 * configs\arp\space_maps.ini (one map's name a line, * for any letters, ; a comment). The list is read once a map, the first time it is asked.
 * A line may add the word shiponly after the name: that map is reached by a ship alone, so the adventure gate leaves it out of its list
 * (h9_vacuum_shiponly). A map the prefix makes a vacuum map takes the word from a line of its own.
 * A line may instead add the word air: that map has air everywhere, and is no vacuum map whatever the prefix says (adv_space_safeasteroid,
 * the MSR's mining base, built with air inside). A line with air is never a vacuum line of its own.
 * The one check of every plugin that asks: ARP_Uniforms for the choking, ARP_H9Gate and ARP_H9Ships to leave vacuum maps out of a random
 * trip and to mark them " (vacuum)" in their lists.
 */

#if defined _ApolloRP_H9Vacuum_included
	#endinput
#endif

#define _ApolloRP_H9Vacuum_included

#include <amxmodx>
#include <amxmisc>

#define H9VAC_LIST 64
#define H9VAC_LEN 64

stock g_H9VacPat[H9VAC_LIST][H9VAC_LEN]
stock bool:g_H9VacShip[H9VAC_LIST] // the line says shiponly
stock bool:g_H9VacAir[H9VAC_LIST]  // the line says air: the map breathes
stock g_H9VacNum
stock bool:g_H9VacRead

// whether a name fits a pattern, in which * stands for any letters or none (letter case does not matter)
stock bool:h9_vacuum_fits(const pattern[],const name[])
{
	new p,n,star = -1,from
	while(name[n])
	{
		if(pattern[p] == '*')
		{
			star = p++
			from = n
		}
		else if(pattern[p] && tolower(pattern[p]) == tolower(name[n]))
		{
			p++
			n++
		}
		else if(star != -1)
		{
			p = star + 1
			n = ++from
		}
		else
			return false
	}
	while(pattern[p] == '*')
		p++

	return !pattern[p]
}

// whether configs\arp\space_maps.ini has the map as a vacuum map (a line with the word air does not count)
stock bool:h9_vacuum_listed(const map[])
{
	if(!g_H9VacRead)
	{
		g_H9VacRead = true
		new path[160],line[128]
		get_configsdir(path,charsmax(path))
		add(path,charsmax(path),"/arp/space_maps.ini")
		new f = fopen(path,"rt")
		if(f)
		{
			while(!feof(f) && g_H9VacNum < H9VAC_LIST)
			{
				line[0] = 0
				fgets(f,line,charsmax(line))
				new cut = contain(line,";")
				if(cut != -1)
					line[cut] = 0
				trim(line)
				if(line[0])
				{
					new word[16]
					parse(line,g_H9VacPat[g_H9VacNum],H9VAC_LEN - 1,word,charsmax(word))
					g_H9VacShip[g_H9VacNum] = bool:equali(word,"shiponly")
					g_H9VacAir[g_H9VacNum++] = bool:equali(word,"air")
				}
			}
			fclose(f)
		}
	}

	for(new i;i < g_H9VacNum;i++)
		if(!g_H9VacAir[i] && h9_vacuum_fits(g_H9VacPat[i],map))
			return true

	return false
}

// whether space_maps.ini says the map has air everywhere (a line of it with the word air), whatever its name begins with
stock bool:h9_vacuum_air(const map[])
{
	if(!map[0])
		return false
	h9_vacuum_listed(map)
	for(new i;i < g_H9VacNum;i++)
		if(g_H9VacAir[i] && h9_vacuum_fits(g_H9VacPat[i],map))
			return true

	return false
}

// whether space_maps.ini says the map is reached by a ship alone (a line of it with the word shiponly), whatever arp_h9_spacesuit is
stock bool:h9_vacuum_shiponly(const map[])
{
	if(!map[0])
		return false
	h9_vacuum_listed(map)
	for(new i;i < g_H9VacNum;i++)
		if(g_H9VacShip[i] && h9_vacuum_fits(g_H9VacPat[i],map))
			return true

	return false
}

// whether the map is a vacuum map: arp_h9_spacesuit 1, no line of space_maps.ini gives it air, and its name begins with arp_h9_vacuum_prefix
// or space_maps.ini has it
stock bool:h9_vacuum_map(const map[])
{
	if(!map[0] || get_cvar_num("arp_h9_spacesuit") < 1 || h9_vacuum_air(map))
		return false

	new prefix[64]
	get_cvar_string("arp_h9_vacuum_prefix",prefix,charsmax(prefix))
	trim(prefix)
	if(prefix[0] && equali(map,prefix,strlen(prefix)))
		return true

	return h9_vacuum_listed(map)
}
