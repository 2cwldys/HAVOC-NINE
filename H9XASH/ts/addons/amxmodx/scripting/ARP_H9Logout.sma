#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>
#include <h9_vgui>
#include <h9_uinfo> // h9_look_on: his game has h9_customvgui on

// H9: ARP_H9Logout -- the wait before a player leaves the server, as before the character screen.
//
// arp_h9_logout_wait <seconds> (0: none, stock): a player who disconnects (the menu's Disconnect, or disconnect typed in the console) stands
// that long in the transporter's light first (ARP_H9Beam), as ARP_H9Central's character screen has him do (arp_h9_central_leavetime).
// His character is saved, and his game leaves when the time is up. If he moves he stays, and is told so. Dead, or not in the world yet,
// he leaves at once. Quitting the game itself is never held.
//
// How: his game is told the seconds as he comes in (the cvar _h9_logout_wait, engine-h9-logout.patch). His game then sends h9_logout
// instead of leaving, and leaves when this plugin answers h9_disconnect_now; h9_logout_cancel tells it he stays. A game without that
// engine change leaves at once, as before.
//
// The countdown is a notice over a loading bar (h9_vgui, the slot "logout.beam"), as /stuck's is; a game without the H9 panels sees the
// same text as a hudmessage.
//
// A mech's pilot (ARP_H9Mech) climbs out first, as from the mech's menu (H9Mech_Eject); then the wait runs as for anybody.

#define TASK_WAIT 48300
#define TASK_TELL 48340
#define MOVE 24.0              // units he may move while he waits

new p_Wait
new g_Left[MAX_PLAYERS + 1]
new g_Secs[MAX_PLAYERS + 1]              // the whole wait, for the bar
new Float:g_At[MAX_PLAYERS + 1][3]

public plugin_precache()
	h9vgui_precache()

public plugin_init()
{
	register_plugin("ARP - H9 Logout","1.0","HAVOC 9")
	p_Wait = register_cvar("arp_h9_logout_wait","0")
	register_clcmd("h9_logout","CmdLogout")
	h9vgui_init("logout")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Logout",ARP_VERSION,"H9","The wait before a player leaves the server")

// the seconds, the server's
wait_seconds()
	return clamp(get_pcvar_num(p_Wait),0,300)

public client_putinserver(id)
{
	if(is_user_bot(id) || is_user_hltv(id))
		return
	remove_task(id + TASK_TELL)
	set_task(3.0,"Tell",id + TASK_TELL)
}

// his game learns the seconds (once it is in, so the line is not lost in the sign-on)
public Tell(task)
{
	new id = task - TASK_TELL
	if(is_user_connected(id))
		client_cmd(id,"_h9_logout_wait %d",wait_seconds())
}

public client_disconnected(id)
{
	remove_task(id + TASK_WAIT)
	remove_task(id + TASK_TELL)
	g_Left[id] = 0
}

public CmdLogout(id)
{
	// a mech's pilot climbs out first (ARP_H9Mech); where he cannot (in the air, no room), he stays and is told why
	if(callfunc_begin("H9Mech_Eject","ARP_H9Mech.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end() < 0)
		{
			client_cmd(id,"h9_logout_cancel")
			return PLUGIN_HANDLED
		}
	}

	new secs = wait_seconds()
	if(secs <= 0 || !is_user_alive(id))
	{
		leave(id)
		return PLUGIN_HANDLED
	}
	if(task_exists(id + TASK_WAIT))
		return PLUGIN_HANDLED

	g_Left[id] = secs
	g_Secs[id] = secs
	pev(id,pev_origin,g_At[id])
	beam(id,secs)
	bar_say(id,secs)
	client_print(id,h9vgui_supported(id) && h9_look_on(id) ? print_console : print_chat,"[HAVOC 9] You leave the server in %d seconds. Move to stay.",secs)
	set_task(1.0,"WaitTick",id + TASK_WAIT,_,_,"b")
	return PLUGIN_HANDLED
}

public WaitTick(task)
{
	new id = task - TASK_WAIT,Float:at[3]
	if(!is_user_connected(id))
	{
		remove_task(task)
		return
	}
	if(!is_user_alive(id))
	{
		remove_task(task)
		leave(id)
		return
	}
	pev(id,pev_origin,at)
	at[2] = g_At[id][2]
	if(get_distance_f(at,g_At[id]) > MOVE)
	{
		remove_task(task)
		beam(id,0)
		leaving(id,0)
		client_cmd(id,"h9_logout_cancel")
		h9vgui_notice_bar(id,"logout.beam","You stay on the server",0,2.0,255,200,120,-1.0,0.3)
		return
	}
	if(--g_Left[id] > 0)
	{
		// the host's own game closes with him and takes his last save down: havoc9.org hears it a moment before
		if(g_Left[id] == 3 && id == 1 && !is_dedicated_server())
			leaving(id,30)
		bar_say(id,g_Left[id])
		return
	}
	remove_task(task)
	if(callfunc_begin("H9Beam_Flash","ARP_H9Beam.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	leave(id)
}

// the countdown on its bar, which empties as the time runs out
bar_say(id,left)
{
	new text[96]
	formatex(text,charsmax(text),"Leaving the server in %d^nMove to stay",left)
	h9vgui_notice_bar(id,"logout.beam",text,left * 1000 / max(1,g_Secs[id]),1.6,200,160,255,-1.0,0.3)
}

// saved, and his game leaves
leave(id)
{
	if(!is_user_connected(id))
		return
	ARP_SaveUser(id)
	// a clean way out: ARP_H9Central tells havoc9.org so, and the character is not marked as left unsafely
	if(callfunc_begin("H9Central_CleanExit","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_end()
	}
	client_cmd(id,"h9_disconnect_now")
}

// ARP_H9Central: he leaves within these seconds, the clean way; 0: he stays
leaving(id,seconds)
{
	if(callfunc_begin("H9Central_Leaving","ARP_H9Central.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}

beam(id,seconds)
{
	if(callfunc_begin("H9Beam_Hold","ARP_H9Beam.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(seconds)
	callfunc_end()
}
