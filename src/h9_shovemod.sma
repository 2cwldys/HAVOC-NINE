#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP_H9Ctx>

#define PLUGIN "Shove Mod"
#define VERSION "1.3"
#define AUTHOR "Styles / H9"

#define PRESS_GAP 0.5 // seconds a player's use of a button or a door must rest before it presses again (a held use key presses once)

new cShove, cCooldown, cInUse, cPress
new bool:g_strategy // an h9_st_ map
new bool:g_duel	// a Duel map (ts_duel.sma)
new gLastShove[MAX_PLAYERS + 1]
new Float:gLastUse[MAX_PLAYERS + 1]
new g_ShoveSound[] = "h9/shove/shove.wav"
new g_EvShove // events/h9_shove.sc: the shover's push of both hands, or a press of one, drawn by client.dll (cl_h9_shovepose)

// what a player presses or pushes with the use key: a lift's or a door's button, and a door
new const g_PressClasses[][] = {"func_button", "func_rot_button", "momentary_rot_button", "func_door", "func_door_rotating"}

public plugin_natives()
{
	// Load even on a server without ARP_H9Ctx; ARP_H9CtxAdd then does nothing.
	set_native_filter("ARP_H9CtxFilter")
}

public plugin_precache()
{
	precache_sound(g_ShoveSound)
	g_EvShove = precache_event(1, "events/h9_shove.sc")
}

public plugin_init()
{
	register_plugin(PLUGIN, VERSION, AUTHOR)
	new map[32]
	get_mapname(map, charsmax(map))
	g_strategy = bool:equali(map, "h9_st_", 6)
	g_duel = get_cvar_num("duel_enabled") == 2 || (get_cvar_num("duel_enabled") == 1 && equali(map, "ts_duel_", 8))
	register_clcmd("say /shove", "shovePlayer")
	cShove = register_cvar("shove_force", "7")
	cCooldown = register_cvar("shove_cooldown", "10")
	cInUse = register_cvar("shove_allow_inuse", "1")
	cPress = register_cvar("shove_press", "1")

	register_forward(FM_PlayerPreThink, "Forward_PlayerPreThink")
	for(new i; i < sizeof g_PressClasses; i++)
		RegisterHam(Ham_Use, g_PressClasses[i], "Ham_PressUse_Post", 1)
}

// A player used a button or a door with his use key (the game's PlayerUse: he is the caller and the activator, the value 1 as the key
// goes down; its 0 as it comes up is no press), and nothing stopped it: his hand presses it (shove_press). A locked door's use counts
// (it rattles), one that ARP_Core keeps shut to him does not (it opens his door menu instead). A door that opens as he walks into it,
// or one a button opens, is no use of his.
public Ham_PressUse_Post(ent, caller, activator, use_type, Float:value)
{
	if(caller != activator || activator < 1 || activator > MaxClients || value == 0.0 || GetHamReturnStatus() >= HAM_SUPERCEDE)
		return HAM_IGNORED
	if(!is_user_alive(activator))
		return HAM_IGNORED

	// a momentary button is used every frame it is held: the time is of the last use, so it presses once
	new Float:now = get_gametime(), Float:last = gLastUse[activator]
	gLastUse[activator] = now
	if(now - last >= PRESS_GAP || now < last)
		press_pose(activator)
	return HAM_IGNORED
}

// The press for another plugin (ARP_H9Ctx's Knock): one hand pushed at the door, the same rest as a use
public h9_shove_press(id)
{
	if(id < 1 || id > MaxClients || !is_user_alive(id))
		return 0
	new Float:now = get_gametime(), Float:last = gLastUse[id]
	if(now - last < PRESS_GAP && now >= last)
		return 0
	gLastUse[id] = now
	press_pose(id)
	return 1
}

public Forward_PlayerPreThink(id)
{
	if(!get_pcvar_num(cInUse))
		return PLUGIN_HANDLED
	// On an ARP map the use key opens the ARP context menu (Shove is an entry there), so don't
	// also fire the raw use-key shove -- that would double up with ARP's own use handling.
	if(get_cvar_num("arp_h9_ctxmenu"))
		return PLUGIN_CONTINUE
	// the same on a Strategy map: st_menu's use-key menu on a teammate or a soldier has a Shove row of its own
	if(g_strategy && get_cvar_num("st_menu_ctx"))
		return PLUGIN_CONTINUE
	// and in the Duel mode (ts_duel.sma): there it asks somebody for a duel
	if(g_duel)
		return PLUGIN_CONTINUE
	if(pev( id, pev_button ) & IN_USE && !(pev( id, pev_oldbuttons ) & IN_USE ) & !is_user_bot(id))
		shovePlayer(id)

	return PLUGIN_CONTINUE
}

public shovePlayer(id)
{
	if(!is_user_alive(id))
		return PLUGIN_HANDLED

	new Index, Body
	get_user_aiming(id, Index, Body, 200)
	if(!Index || !is_user_alive(Index))
		return PLUGIN_HANDLED

	do_shove(id, Index)
	return PLUGIN_HANDLED
}

// Apply the shove of `id` on `target`: enforce the per-player cooldown and the crouch guard, fling
// the target away, play the shove sound, and tell both players. Shared by the /shove command, the
// use key, and the ARP context-menu entry.
do_shove(id, target)
{
	if(get_systime() - gLastShove[id] < get_pcvar_num(cCooldown))
	{
		client_print(id, print_chat, "[Shove Mod] Your muscles are weak from shoving the player. You must wait to do it again. (%i)", (get_pcvar_num(cCooldown) - (get_systime() - gLastShove[id])))
		return
	}

	new Float:size[3]
	pev(id, pev_size, size)
	if(size[2] < 72.0)
	{
		client_print(id, print_chat, "[Shove Mod] You can't shove somebody while doing that action.")
		return
	}

	new pName[64], tName[64]
	get_user_name(id, pName, 63)
	get_user_name(target, tName, 63)

	new Float:velocity[3], Float:shover[3], Float:shovee[3]
	pev(id, pev_origin, shover)
	pev(target, pev_origin, shovee)
	for(new Count; Count < 3; Count++)
		velocity[Count] = (shovee[Count] - shover[Count]) * get_pcvar_float(cShove)
	set_pev(target, pev_velocity, velocity)

	emit_sound(target, CHAN_BODY, g_ShoveSound, VOL_NORM, ATTN_NORM, 0, PITCH_NORM)
	shove_pose(id)
	client_print(id, print_chat, "[Shove Mod] You have just shoved %s!", tName)
	client_print(target, print_chat, "[Shove Mod] You have just been shoved by %s!", pName)
	gLastShove[id] = get_systime()

	// a roaming bot may take it for an attack (tsrp_roambots_shove); asked only of a plugin that runs
	new plugin = is_plugin_loaded("tsrp_roambots.amxx", true), t[2], status[16]
	if(plugin < 0)
		return
	get_plugin(plugin, t, 1, t, 1, t, 1, t, 1, status, charsmax(status))
	if((equal(status, "running") || equal(status, "debug")) && callfunc_begin("tsrp_roambots_shoved", "tsrp_roambots.amxx") == 1)
	{
		callfunc_push_int(target)
		callfunc_push_int(id)
		callfunc_end()
	}
}

// Every game that sees the shover pushes both his hands out and back, his body behind them (client.dll's contextual animation
// H9CA_SHOVE, its switch cl_h9_shovepose). The event carries nothing but who shoved; the engine sends it where he can be seen,
// and a game without the animation ignores it
shove_pose(id)
{
	new Float:zero[3]
	if(g_EvShove)
		engfunc(EngFunc_PlaybackEvent, 0, id, g_EvShove, 0.0, zero, zero, 0.0, 0.0, 0, 0, 0, 0)
}

// The same event, lighter: one hand pushed out a little and back (H9CA_PRESS, its iparam1 1), when shove_press is 1
press_pose(id)
{
	new Float:zero[3]
	if(g_EvShove && get_pcvar_num(cPress))
		engfunc(EngFunc_PlaybackEvent, 0, id, g_EvShove, 0.0, zero, zero, 0.0, 0.0, 1, 0, 0, 0)
}

// ---- ARP context menu (the use key on a player) : offer "Shove" ----
public ARP_H9CtxBuild(id, target)
	shove_row(id, "ctx_shove")

// the row, greyed while crouched or tired; its handler is the player's or the NPC's
shove_row(id, const handler[])
{
	new note[34] = ""
	new bool:ok = true

	new Float:size[3]
	pev(id, pev_size, size)
	new remain = get_pcvar_num(cCooldown) - (get_systime() - gLastShove[id])

	if(size[2] < 72.0)
	{
		ok = false
		copy(note, 33, "not while crouched")
	}
	else if(remain > 0)
	{
		ok = false
		formatex(note, 33, "wait %ds", remain)
	}
	ARP_H9CtxAdd("Shove", handler, ok, note)
}

// Seconds before `id` may shove again, for another plugin's menu row
public h9_shove_wait(id)
{
	if(id < 1 || id > MaxClients)
		return 0
	new remain = get_pcvar_num(cCooldown) - (get_systime() - gLastShove[id])
	return remain > 0 ? remain : 0
}

public ctx_shove(id, target)
{
	do_shove(id, target)
}

// ---- ARP context menu on one of msscript's NPCs (ARP_H9CtxBuildNpc) : offer "Shove" ----
public ARP_H9CtxBuildNpc(id, npc)
	shove_row(id, "ctx_shove_npc")

public ctx_shove_npc(id, npc)
	do_shove_npc(id, npc)

// A shove on an NPC: the cooldown and the crouch guard as on a player, and msscript pushes it (msscript_npc_push: its push resistance counts, msscript keeps its
// own movement). Its name is in its noise2 (msscript's botfoes.cpp)
do_shove_npc(id, npc)
{
	if(get_systime() - gLastShove[id] < get_pcvar_num(cCooldown))
	{
		client_print(id, print_chat, "[Shove Mod] Your muscles are weak from shoving. You must wait to do it again. (%i)", (get_pcvar_num(cCooldown) - (get_systime() - gLastShove[id])))
		return
	}

	new Float:size[3]
	pev(id, pev_size, size)
	if(size[2] < 72.0 || !pev_valid(npc))
		return

	new tName[33]
	pev(npc, pev_noise2, tName, 32)
	if(!tName[0])
		copy(tName, 32, "them")

	new Float:velocity[3], Float:shover[3], Float:shovee[3]
	pev(id, pev_origin, shover)
	pev(npc, pev_origin, shovee)
	for(new Count; Count < 3; Count++)
		velocity[Count] = (shovee[Count] - shover[Count]) * get_pcvar_float(cShove)
	server_cmd("msscript_npc_push %d %.0f %.0f %.0f", npc, velocity[0], velocity[1], velocity[2])

	emit_sound(npc, CHAN_BODY, g_ShoveSound, VOL_NORM, ATTN_NORM, 0, PITCH_NORM)
	shove_pose(id)
	client_print(id, print_chat, "[Shove Mod] You have just shoved %s!", tName)
	gLastShove[id] = get_systime()
}
