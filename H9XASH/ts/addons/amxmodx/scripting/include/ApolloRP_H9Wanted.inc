/*
 * ApolloRP_H9Wanted.inc -- H9: telling ARP_H9Wanted of a crime (docs\ARP_WANTED.txt). ARP_H9Wanted decides whether it counts and what it costs.
 * Without that plugin, or with arp_h9_wanted 0, nothing happens.
 */

#if defined _ApolloRP_H9Wanted_included
	#endinput
#endif

#define _ApolloRP_H9Wanted_included

#include <amxmodx>

#define H9_CRIME_CUFF 1         // cuffing a member (ARP_H9Wanted hears of it by itself: Player_Cuffed)
#define H9_CRIME_TIE  2         // tying or gagging a member
#define H9_CRIME_TAKE 3         // taking things or money from a member in a search
#define H9_CRIME_ROB  4         // robbing an NPC in a town the faction holds
#define H9_CRIME_LOCK 5         // picking a lock in a town the faction holds

// The stars of a bounty, 0 to 5, for the WANTED panel (ARP_HUD) and the hunters (ARP_H9Wanted): 4 from attack on, which is arp_h9_wanted_attack, and 5 from five times that.
// An attack below 1 counts as 1000.
stock h9_stars(bounty,attack)
{
	if(bounty < 1)
		return 0
	if(attack < 1)
		attack = 1000

	return bounty >= attack * 5 ? 5 : bounty >= attack ? 4 : bounty >= attack / 2 ? 3 : bounty >= attack / 4 ? 2 : 1
}

// A public function of ARP_H9Wanted with the numbers it takes; none when the plugin does not run (a call into one that did not load would end the caller)
stock h9_wanted_call(const func[],a,b,c,d = -1,none = 0)
{
	new plugin = is_plugin_loaded("ARP_H9Wanted.amxx",true),t[2],status[16]
	if(plugin < 0)
		return none

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,15)
	if((!equal(status,"running") && !equal(status,"debug")) || callfunc_begin(func,"ARP_H9Wanted.amxx") != 1)
		return none

	callfunc_push_int(a)
	callfunc_push_int(b)
	callfunc_push_int(c)
	if(d != -1)
		callfunc_push_int(d)

	return callfunc_end()
}

// The stars that the members of this side see over a player's head, 0 to 5
stock h9_wanted_stars(id,side)
{
	new name[4],status[16],plugin = is_plugin_loaded("ARP_H9Wanted.amxx",true)
	if(plugin < 0)
		return 0
	get_plugin(plugin,name,3,name,3,name,3,name,3,status,15)
	if((!equal(status,"running") && !equal(status,"debug")) || callfunc_begin("H9Wanted_StarsFor","ARP_H9Wanted.amxx") != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(side)

	return callfunc_end()
}

// The law of a town (arp_h9_town_law): while a faction holds the town a player stands in, its members are the police there. ARP_H9Wanted answers; 0 without it, outside every
// town, in a town the Proletarians hold, without team play, and with arp_h9_town_law 0: the police are then who has the police access, as everywhere.
#define H9_LAW_SIDE  0          // the side that holds the town he stands in (ARP_H9_SideOf's numbers)
#define H9_LAW_IS    1          // 1 when he is of that side
#define H9_LAW_COUNT 2          // how many others of that side are in the game, its soldiers among them

stock h9_town_law(id,what = H9_LAW_IS)
	return h9_wanted_call("H9Law_Town",id,what,0)

// whether he may do what police may do, where he stands
stock h9_is_law(id)
	return ARP_IsCop(id) || h9_town_law(id)

// id has done this to victim, whose faction may put a bounty on him for it: 1 when it did
stock h9_crime(id,victim,kind)
	return h9_wanted_call("H9Wanted_Crime",id,victim,0,kind)

// id has robbed somebody where he stands (door 0), or picked the lock of this door: the faction that holds the town may put a bounty on him for it
stock h9_crime_town(id,door,kind)
	return h9_wanted_call("H9Wanted_TownCrime",id,door,kind)

// id has done something in the town he stands in that wants him with this many stars at least (the Electronic Lockpick: ARP_H9Lockpick): the faction that holds the town raises its
// bounty on him to what they take, when he has less. Its side when it did, 0 when nobody did (outside every town, a town the Proletarians hold, as for any crime)
stock h9_crime_stars(id,stars)
	return h9_wanted_call("H9Wanted_StarsCrime",id,stars,0)
