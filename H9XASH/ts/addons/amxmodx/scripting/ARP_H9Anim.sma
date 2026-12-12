#include <amxmodx>
#include <ApolloRP>

// H9: ARP_H9Anim -- the contextual animations on a roleplay map (docs\CONTEXT_ANIMATIONS.txt).
//
// With arp_h9_wrist 1 a player's left wrist comes up, a purple light on it, while a window or menu of Apollo RP is open for him; he sees it on his view model and everyone else
// on his model, and it goes down when the last one closes. The game library (dlls\h9_ctxanim.cpp) runs it and decides who may show it; this plugin turns it on for the map with its
// server command h9_anim and tells it two things only Apollo RP knows:
//
//   MENUS. A window that the client draws (the inventory, the context menu) the client knows itself. A menu of AMX Mod X, drawn as text or as an H9 panel, says nothing about whose it is.
//   include\ApolloRP_H9Anim.inc, which every Apollo RP plugin has through ApolloRP.inc, calls H9Anim_MenuUp here each time one of them puts a menu up. The menu's two numbers are
//   kept, and it counts as open for as long as AMX Mod X says the player has that very menu, and no longer than the time it was shown for: an admin's, a vote's or a map chooser's menu never counts.
//   A menu that takes its place with no gap between (a sub-menu, however its plugin showed it) is the open one from then on: the wrist stays up until no menu is open.
//
//   HELD HANDS. A player in handcuffs (ARP_JailMod) or tied with a rope (ARP_Items) raises nothing. Asked of people only, and from ANIM_SETTLE seconds after they join: ARP_JailMod keeps
//   the cuffs in a class that all bots share and that closes when one of them leaves, and the class of a player who comes back at once may be the one that is just being closed; asking
//   then is a runtime error in both plugins.
//
// The cvar is arp_h9_wrist, 0 in the plugin (stock Apollo RP: nothing moves), 1 in arp.cfg; read live. A game library without the animations has no cvar h9_ctxanim, and the plugin then
// does nothing.

#define ANIM_TICK       0.2
#define ANIM_SETTLE     5.0
#define ANIM_HOLD_EVERY 3       // the handcuffs and the rope are asked about at every third pass

// what H9_RopeState answers: bit 0, he is tied
#define ROPE_TIED       1

new p_Wrist

new g_On
new g_Pass
new g_Up[MAX_PLAYERS + 1]       // the library has been told that a menu is open for him
new g_Held[MAX_PLAYERS + 1]
new Float:g_Joined[MAX_PLAYERS + 1]
new g_Menu[MAX_PLAYERS + 1]     // the menu that was put up for him last by an Apollo RP plugin
new g_NewMenu[MAX_PLAYERS + 1]
new Float:g_Until[MAX_PLAYERS + 1] // when it leaves the screen by itself, 0.0 for never: AMX Mod X says he has it until he presses a key

public plugin_init()
{
	ARP_RegisterPlugin("H9 Contextual Animations","1.0","H9","The wrist that comes up with a window or menu of Apollo RP")

	p_Wrist = register_cvar("arp_h9_wrist","0")

	if(get_cvar_pointer("h9_ctxanim"))
		set_task(ANIM_TICK,"anim_tick",_,_,_,"b")
}

public client_putinserver(id)
{
	anim_forget(id)
	g_Joined[id] = get_gametime()
}

public client_disconnected(id)
	anim_forget(id)

anim_forget(id)
{
	g_Up[id] = 0
	g_Held[id] = 0
	g_Menu[id] = 0
	g_NewMenu[id] = -1
}

// from include\ApolloRP_H9Anim.inc: an Apollo RP plugin has put a menu up for a player, 0 for everyone, for so many seconds, -1 for no limit
public H9Anim_MenuUp(id,Time)
{
	if(!g_On)
		return

	if(id)
	{
		anim_menu(id,Time)

		return
	}

	for(new i = 1;i <= MAX_PLAYERS;i++)
	{
		if(is_user_connected(i))
			anim_menu(i,Time)
	}
}

anim_menu(id,Time)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return

	new Page
	if(!player_menu_info(id,g_Menu[id],g_NewMenu[id],Page))
		return

	g_Up[id] = 1
	g_Until[id] = Time > 0 ? get_gametime() + float(Time) : 0.0
	server_cmd("h9_anim menu %d 1",id)
}

public anim_tick()
{
	new On = get_pcvar_num(p_Wrist) ? 1 : 0
	if(On != g_On)
	{
		g_On = On
		server_cmd("h9_anim on %d",On)

		// what was told while it was on is told again when it is on again
		for(new i = 1;i <= MAX_PLAYERS;i++)
		{
			if(g_Up[i])
				server_cmd("h9_anim menu %d 0",i)

			if(g_Held[i])
				server_cmd("h9_anim hold %d 0",i)

			anim_forget(i)
		}
	}

	if(!On)
		return

	new Float:Now = get_gametime()
	new bool:Hold = (++g_Pass % ANIM_HOLD_EVERY) == 0
	for(new id = 1,Menu,NewMenu,Page;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue

		if(g_Up[id])
		{
			new bool:open = player_menu_info(id,Menu,NewMenu,Page) != 0
			// a menu put up in its place with no gap between (a sub-menu of Apollo RP's, whichever way its plugin showed it) is the one open now: the wrist stays up
			if(open && (Menu != g_Menu[id] || NewMenu != g_NewMenu[id]) && (Menu > 0 || NewMenu >= 0))
			{
				g_Menu[id] = Menu
				g_NewMenu[id] = NewMenu
				g_Until[id] = 0.0
			}
			else if(!open || (g_Until[id] && Now >= g_Until[id]))
			{
				g_Up[id] = 0
				server_cmd("h9_anim menu %d 0",id)
			}
		}

		if(!Hold || Now < g_Joined[id] + ANIM_SETTLE || is_user_bot(id))
			continue

		new Held = (is_user_alive(id) && (anim_ask("ARP_JailMod.amxx","H9_Cuffed",id) || (anim_ask("ARP_Items.amxx","H9_RopeState",id) & ROPE_TIED))) ? 1 : 0
		if(Held != g_Held[id])
		{
			g_Held[id] = Held
			server_cmd("h9_anim hold %d %d",id,Held)
		}
	}
}

// what a public function of another plugin answers for one player, 0 when the plugin or the function is not there
anim_ask(const Plugin[],const Func[],id)
{
	if(callfunc_begin(Func,Plugin) != 1)
		return 0

	callfunc_push_int(id)

	return callfunc_end()
}
