#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>

// H9: ARP_H9Travel -- the characters and the ships before the players walk from one adventure map to the next.
//
// msscript's exits (src\plugin\travel.cpp) change the map. Before they do they ask here, from the server console, and read the answer in arp_h9_travel_got:
//
//   arp_h9_travel go <map>     everybody is saved, and ARP_H9Ships puts the ships of those who travel into orbit
//   arp_h9_travel ask          how far that is
//   arp_h9_travel off          the map does not change after all
//
//   arp_h9_travel_got          1 everything is written, 0 not yet, 2 nobody can travel now
//
// Without central characters Apollo RP writes a player to the server's own database, at once and again as the map ends. Central ones are written when ARP_H9Central has the
// answer of havoc9.org for every one of them: the adventure part of a character is not sent as a map ends, so the map has to wait for it.

#define SAVE_SECONDS 1.0     // at least that long between the save and the change of the map

new p_Got
new Float:g_Since
new bool:g_Going

public plugin_init()
{
	register_plugin("ARP - H9 Travel","1.0","HAVOC 9")
	p_Got = register_cvar("arp_h9_travel_got","-1")
	register_srvcmd("arp_h9_travel","CmdTravel")
}

// A public function of a plugin that may not be there: what it says, or none
ask(const plugin[],const func[],none)
{
	if(is_plugin_loaded(plugin,true) < 0 || callfunc_begin(func,plugin) != 1)
		return none

	return callfunc_end()
}

public CmdTravel()
{
	new what[8]
	read_argv(1,what,charsmax(what))
	if(equali(what,"go"))
		set_pcvar_num(p_Got,go())
	else if(equali(what,"ask"))
		set_pcvar_num(p_Got,g_Going ? written() : 2)
	else if(equali(what,"off"))
	{
		if(g_Going)
			ask("ARP_H9Ships.amxx","H9Ships_ExitOff",0)
		g_Going = false
		set_pcvar_num(p_Got,1)
	}
	else
		server_print("arp_h9_travel go <map> | ask | off")

	return PLUGIN_HANDLED
}

go()
{
	if(!ask("ARP_H9Ships.amxx","H9Ships_ExitGo",1))
		return 2

	g_Going = true
	g_Since = get_gametime()
	for(new id = 1;id <= MaxClients;id++)
		if(is_user_connected(id) && ARP_PlayerReady(id))
			ARP_SaveUser(id)

	return 0
}

written()
{
	if(get_gametime() - g_Since < SAVE_SECONDS)
		return 0

	new ships = ask("ARP_H9Ships.amxx","H9Ships_ExitWrote",1)

	return ships != 1 ? ships : ask("ARP_H9Central.amxx","H9Central_Written",1)
}
