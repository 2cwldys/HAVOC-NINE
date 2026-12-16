#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Events>

// H9: ARP_H9Sit -- /sit (or arp_sit): the player sits down where he stands, and gets up again with /sit once more.
//
// SITTING is crouching held by the server: every command of his has the duck key down (FM_CmdStart), whatever keys he presses, so he
// stays down until he gets up. As he sits and as he gets up he does it in character, as /me does it: "* <name> sits down." and
// "* <name> gets up." (his own say "/me ...", which ARP_TalkArea sends to those near him, as /me typed).
//
// He gets up by himself, without a line, when he dies, spawns, is cuffed or jailed, or leaves. He cannot sit while dead, cuffed, in jail,
// or piloting a mech (ARP_H9Mech's H9Mech_Piloting). Bots do not sit.
//
// arp_h9_sit 0 (the plugin's own default) is stock Apollo RP: no /sit.

new p_On

new bool:g_Sit[MAX_PLAYERS + 1]

public plugin_init()
{
	register_plugin("ARP - H9 Sit","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_sit","0")

	ARP_RegisterCmd("arp_sit","CmdSit","- sit down where you stand; again: get up")
	ARP_RegisterChat("/sit","CmdSit","- sit down where you stand; again: get up")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
	ARP_RegisterEvent("Player_Jail","EventJail")

	register_forward(FM_CmdStart,"FwCmdStart")
	RegisterHam(Ham_Spawn,"player","FwSpawn",1)
	register_event("DeathMsg","EventDeath","a")
}

public client_disconnected(id)
	g_Sit[id] = false

public CmdSit(id)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return PLUGIN_HANDLED

	if(!get_pcvar_num(p_On))
	{
		ARP_ClientPrint(id,"There is no /sit on this server.")
		return PLUGIN_HANDLED
	}

	if(g_Sit[id])
	{
		g_Sit[id] = false
		client_cmd(id,"say ^"/me gets up.^"")
		return PLUGIN_HANDLED
	}

	if(!is_user_alive(id) || pev(id,pev_iuser1))
		ARP_ClientPrint(id,"You can sit only while you are alive and in the world.")
	else if(piloting(id))
		ARP_ClientPrint(id,"Not while you pilot a mech.")
	else if(restrained(id))
		ARP_ClientPrint(id,"Not while you are cuffed or in jail.")
	else
	{
		g_Sit[id] = true
		client_cmd(id,"say ^"/me sits down.^"")
	}

	return PLUGIN_HANDLED
}

// while he sits, the duck key is down in every command of his
public FwCmdStart(id,uc,seed)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Sit[id])
		return FMRES_IGNORED

	if(!is_user_alive(id))
	{
		g_Sit[id] = false
		return FMRES_IGNORED
	}

	set_uc(uc,UC_Buttons,get_uc(uc,UC_Buttons) | IN_DUCK)
	return FMRES_HANDLED
}

public FwSpawn(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Sit[id] = false
}

public EventDeath()
{
	new id = read_data(2)
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Sit[id] = false
}

// Player_Cuffed: the player is the first cell, the third says he is cuffed now (1) or let go (0)
public EventCuffed(Name[],Data[],Len)
{
	#pragma unused Name,Len
	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && Data[2])
		g_Sit[Data[0]] = false
}

// Player_Jail: the player is the second cell
public EventJail(Name[],Data[],Len)
{
	#pragma unused Name,Len
	if(Data[1] >= 1 && Data[1] <= MAX_PLAYERS)
		g_Sit[Data[1]] = false
}

bool:piloting(id)
{
	new plugin = is_plugin_loaded("ARP_H9Mech.amxx",true)
	if(plugin < 0)
		return false
	new fid = get_func_id("H9Mech_Piloting",plugin)
	if(fid < 0 || callfunc_begin_i(fid,plugin) != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() > 0
}

// cuffed or in jail: ARP_JailMod's H9_Restrained, where it runs
bool:restrained(id)
{
	new plugin = is_plugin_loaded("ARP_JailMod.amxx",true)
	if(plugin < 0)
		return false
	new fid = get_func_id("H9_Restrained",plugin)
	if(fid < 0 || callfunc_begin_i(fid,plugin) != 1)
		return false
	callfunc_push_int(id)
	return callfunc_end() > 0
}
