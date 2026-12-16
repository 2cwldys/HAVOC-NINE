#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>

// H9: ARP_H9Switch -- one switch for everything HAVOC 9 added to Apollo RP (docs\APOLLO_RP.txt, 10).
//
// arp_h9 1 (the default): each addition follows its own cvar. arp_h9 0: every addition is held at its stock value, whatever arp.cfg, a mapconfig or the console says, and the
// server plays Apollo RP as it was: the text menus and HUD, "$", no cells, no windows, no tax, no siege, no uniforms, no central characters, no ships. What mends a fault of stock
// Apollo RP or lets it run on this game has no part in it and stays (docs\ARP_H9_ADDITIONS.txt, 7); so do the maps' own data (jobs, NPCs, properties).
//
// It belongs in configs\arp\arp.cfg: some additions are decided as the map loads, before the server has run any file, and are read from there (ApolloRP_H9Cfg.inc, which knows
// arp_h9 too). Changed while a map runs, 0 counts within a second for all but those; 1 counts from the next map, when the files give every cvar its value again.
//
// THE TABLE (include\ApolloRP_H9Cfg.inc, g_H9Off) names every H9 cvar: with its stock value, or as a detail of another switch. tools\check_arp_docs.py fails when a plugin
// registers an arp_h9_ cvar that is not in it.

new p_H9
new bool:g_Off

public plugin_init()
{
	p_H9 = register_cvar("arp_h9","1")
	register_srvcmd("arp_h9_apply","CmdApply",-1,"- applies arp_h9 (run by the plugin itself after arp.cfg)")
	register_concmd("arp_h9_state","CmdState",ADMIN_CFG,"- says whether HAVOC 9's additions to Apollo RP are on, and what each switch is at")

	// the core's plugin_init, which ran before this one, has queued arp.cfg: this comes straight after it
	server_cmd("arp_h9_apply")
	set_task(1.0,"Poll",_,_,_,"b")
}

public ARP_Error(const Reason[])
	pause("d")

public ARP_Init()
	ARP_RegisterPlugin("H9 Switch",ARP_VERSION,"H9","One switch for everything H9 added to Apollo RP")

public CmdApply()
{
	Poll()
	return PLUGIN_HANDLED
}

public Poll()
{
	new bool:Off = get_pcvar_num(p_H9) == 0
	if(Off != g_Off)
	{
		g_Off = Off
		if(Off)
			log_amx("[ARP] arp_h9 is 0: every HAVOC 9 addition is held at its stock value, and this server plays original Apollo RP.")
		else
			log_amx("[ARP] arp_h9 is 1: HAVOC 9's additions follow their own cvars again from the next map.")
	}
	if(!Off)
		return

	new Now[32]
	for(new i;i < sizeof g_H9Off;i++)
	{
		if(equal(g_H9Off[i][H9OFF_STOCK],H9OFF_DETAIL) || !cvar_exists(g_H9Off[i][H9OFF_NAME]))
			continue

		get_cvar_string(g_H9Off[i][H9OFF_NAME],Now,charsmax(Now))
		if(!equal(Now,g_H9Off[i][H9OFF_STOCK]))
			set_cvar_string(g_H9Off[i][H9OFF_NAME],g_H9Off[i][H9OFF_STOCK])
	}
}

public CmdState(id,level,cid)
{
	if(!cmd_access(id,level,cid,1))
		return PLUGIN_HANDLED

	new Now[32],Differ
	console_print(id,"[ARP] arp_h9 is %d: HAVOC 9's additions %s.",get_pcvar_num(p_H9),g_Off ? "are off, this is original Apollo RP" : "follow their own cvars")
	for(new i;i < sizeof g_H9Off;i++)
	{
		if(equal(g_H9Off[i][H9OFF_STOCK],H9OFF_DETAIL) || !cvar_exists(g_H9Off[i][H9OFF_NAME]))
			continue

		get_cvar_string(g_H9Off[i][H9OFF_NAME],Now,charsmax(Now))
		if(equal(Now,g_H9Off[i][H9OFF_STOCK]))
			continue

		console_print(id,"  %s ^"%s^" (stock ^"%s^")",g_H9Off[i][H9OFF_NAME],Now,g_H9Off[i][H9OFF_STOCK])
		Differ++
	}
	console_print(id,"[ARP] %d switch%s not at the stock value.",Differ,Differ == 1 ? " is" : "es are")
	return PLUGIN_HANDLED
}
