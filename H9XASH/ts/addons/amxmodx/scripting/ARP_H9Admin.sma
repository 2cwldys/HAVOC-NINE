#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Spot>
#include <ApolloRP_H9Vacuum>
#include <h9_presence>
#include <h9_vgui>

// H9: ARP_H9Admin -- what an admin does with a player on a roleplay or adventure map (arp_h9_admin_tools 1; 0 switches all of it off).
//
// In the console, or in chat with / and without the arp_ ("/bring Tim"). <player>: a part of his name, or #userid.
//   arp_bring <player>            he comes to a free place beside the admin
//   arp_goto <player>             the admin goes to a free place beside him
//   arp_sendback <player>         he goes back to where he was before the last of these (an admin may name himself)
//   arp_hold <player> [reason]    he stands still, with a blue glow, until he is let go
//   arp_release <player>          he is let go
//
// WHO: as arp_opendoor (ARP_H9Central, H9Central_AdminMay): with the central database in use its admins, their character in play; on a server without it the server's
// own admins (the letter h, ADMIN_CFG). Nobody else. An admin is not held by another.
//
// BRING AND GOTO never put anybody into a wall or a person (ApolloRP_H9Spot): with no free place near, nobody is moved. Who pilots a mech climbs out first. Refused, with the
// reason, for one who is dead, at the character screen, on his way aboard a ship, and on a map that only ships reach. The transporter's light shows it (ARP_H9Beam).
//
// HELD he looks around and talks, and that is all: he does not move, shoot, use, drop, trade, open a menu or change his character, and nothing hurts him. All of it is set
// anew in every frame, so a spawn or another plugin does not undo it. A banner says so, with the reason. Leaving does not end it: it is kept with his havoc9.org account
// (without one, his Steam ID, or his address) in data/arp_h9_admin_holds.txt, over a map change too, until he is let go or arp_h9_admin_hold_max minutes are over (30; 0: no end).
//
// Every use is in the server's log.

#define TICK_TASK 48500
#define GLOW      19             // kRenderFxGlowShell
#define KEY_LEN   48
#define WHY_LEN   64

enum _:HOLD
{
	H_UNTIL,                     // get_systime; 0: no end
	H_BY[33],
	H_WHY[WHY_LEN]
}

new p_On
new p_Max

new Trie:g_Holds                 // his key: HOLD
new Array:g_HoldKeys                 // the keys in it, for the file
new g_File[128]

new bool:g_Held[MAX_PLAYERS + 1]
new g_HeldKey[MAX_PLAYERS + 1][KEY_LEN]
new Float:g_At[MAX_PLAYERS + 1][3]
new Float:g_Health[MAX_PLAYERS + 1]
new g_Fx[MAX_PLAYERS + 1],g_FxMode[MAX_PLAYERS + 1],Float:g_FxAmt[MAX_PLAYERS + 1],Float:g_FxColor[MAX_PLAYERS + 1][3]
new Float:g_Told[MAX_PLAYERS + 1]

new bool:g_Back[MAX_PLAYERS + 1]
new Float:g_BackAt[MAX_PLAYERS + 1][3]

public plugin_natives()
	set_native_filter("NativeFilter")

// a game without h9_presence: nobody has an account there
public NativeFilter(const name[],index,trap)
{
	#pragma unused index
	return equal(name,"h9p_",4) && !trap ? PLUGIN_HANDLED : PLUGIN_CONTINUE
}

public plugin_precache()
	h9vgui_precache()

public plugin_init()
{
	register_plugin("ARP - H9 Admin","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_admin_tools","1")
	p_Max = register_cvar("arp_h9_admin_hold_max","30")

	register_clcmd("arp_bring","CmdBring",-1,"<player> - an admin brings a player to his side")
	register_clcmd("arp_goto","CmdGoto",-1,"<player> - an admin goes to a player's side")
	register_clcmd("arp_sendback","CmdBack",-1,"<player> - an admin sends a player back to where he was")
	register_clcmd("arp_hold","CmdHold",-1,"<player> [reason] - an admin holds a player in place")
	register_clcmd("arp_release","CmdRelease",-1,"<player> - an admin lets a held player go")
	ARP_AddChat(_,"Said")

	register_forward(FM_CmdStart,"FwCmdStart")
	register_forward(FM_PlayerPreThink,"FwPreThink")
	RegisterHam(Ham_TakeDamage,"player","Hurt")
	h9vgui_init("arpadmin")

	g_Holds = TrieCreate()
	g_HoldKeys = ArrayCreate(KEY_LEN,8)
	holds_read()
	set_task(1.0,"Tick",TICK_TASK,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Admin","1.0","HAVOC 9","Admins bring, go to and hold players")

public ARP_Error(const Reason[])
{
	#pragma unused Reason
	remove_task(TICK_TASK)
	pause("d")
}

public plugin_end()
{
	TrieDestroy(g_Holds)
	ArrayDestroy(g_HoldKeys)
}

public client_putinserver(id)
	forget(id)

public client_disconnected(id)
	forget(id)

forget(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	g_Held[id] = false
	g_HeldKey[id][0] = 0
	g_Back[id] = false
	g_Told[id] = 0.0
}

// ---------------------------------------------------------------------------------------------------------------------- who may, and whom

bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false
	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
	return equal(status,"running") || equal(status,"debug")
}

// a public of another plugin about a player; none when that plugin does not run
ask(const func[],const file[],id,none = 0)
{
	if(!runs(file) || callfunc_begin(func,file) != 1)
		return none
	callfunc_push_int(id)
	return callfunc_end()
}

bool:admin(id)
{
	new may = ask("H9Central_AdminMay","ARP_H9Central.amxx",id,-1)
	return may < 0 ? (get_user_flags(id) & ADMIN_CFG) != 0 : may != 0
}

bool:may(id)
{
	if(!is_user_connected(id))
		return false
	if(!get_pcvar_num(p_On))
	{
		say(id,"The admins' player commands are switched off on this server.")
		return false
	}
	if(!admin(id))
	{
		say(id,"That is for admins alone.")
		return false
	}
	return true
}

say(id,const text[],any:...)
{
	static line[192]
	vformat(line,charsmax(line),text,3)
	client_print(id,print_chat,"[ADMIN] %s",line)
	client_print(id,print_console,"[ADMIN] %s",line)
}

// The player that is meant: #userid, his whole name, or a part that no other name has
who(id,const arg[])
{
	new found,name[33],n
	if(arg[0] == '#')
		found = find_player("k",str_to_num(arg[1]))
	else if(arg[0])
	{
		for(new p = 1;p <= get_maxplayers();p++)
		{
			if(!is_user_connected(p))
				continue
			get_user_name(p,name,charsmax(name))
			if(equali(name,arg))
			{
				found = p
				n = 1
				break
			}
			if(containi(name,arg) >= 0)
			{
				found = p
				n++
			}
		}
		if(n > 1)
		{
			say(id,"More than one player's name has ^"%s^" in it.",arg)
			return 0
		}
	}
	if(!found)
		say(id,arg[0] ? "There is no such player." : "Say which player: a part of the name, or #userid.")
	return found
}

// the player's words after the command
words(first[],flen,rest[],rlen)
{
	static all[192]
	read_args(all,charsmax(all))
	trim(all)
	argbreak(all,first,flen,rest,rlen)
	trim(rest)
	remove_quotes(rest)
	trim(rest)
}

log_use(id,const what[],p,const more[] = "")
{
	new a[33],b[33],aid[36],bid[36]
	get_user_name(id,a,charsmax(a))
	get_user_name(p,b,charsmax(b))
	get_user_authid(id,aid,charsmax(aid))
	get_user_authid(p,bid,charsmax(bid))
	log_amx("[arp_h9_admin] %s (%s, account %d) %s %s (%s, account %d)%s%s",a,aid,account(id),what,b,bid,account(p),more[0] ? ": " : "",more)
}

account(id)
	return is_plugin_loaded("h9_presence.amxx",true) >= 0 ? h9p_account(id) : 0

// ---------------------------------------------------------------------------------------------------------------------- the commands

public CmdBring(id)
{
	new arg[33],rest[4]
	words(arg,charsmax(arg),rest,charsmax(rest))
	bring(id,arg)
	return PLUGIN_HANDLED
}

public CmdGoto(id)
{
	new arg[33],rest[4]
	words(arg,charsmax(arg),rest,charsmax(rest))
	go_to(id,arg)
	return PLUGIN_HANDLED
}

public CmdBack(id)
{
	new arg[33],rest[4]
	words(arg,charsmax(arg),rest,charsmax(rest))
	send_back(id,arg)
	return PLUGIN_HANDLED
}

public CmdHold(id)
{
	new arg[33],why[WHY_LEN]
	words(arg,charsmax(arg),why,charsmax(why))
	hold_him(id,arg,why)
	return PLUGIN_HANDLED
}

public CmdRelease(id)
{
	new arg[33],rest[4]
	words(arg,charsmax(arg),rest,charsmax(rest))
	release(id,arg)
	return PLUGIN_HANDLED
}

// The same in chat. Nothing of it is seen by the others
public Said(id,mode,args[])
{
	if(args[0] != '/')
		return PLUGIN_CONTINUE
	new cmd[16],all[192],arg[33],rest[WHY_LEN]
	copy(all,charsmax(all),args)
	argbreak(all,cmd,charsmax(cmd),all,charsmax(all))
	new what = equali(cmd,"/bring") ? 1 : equali(cmd,"/goto") ? 2 : equali(cmd,"/sendback") ? 3 : equali(cmd,"/hold") ? 4 : equali(cmd,"/release") ? 5 : 0
	if(!what)
		return PLUGIN_CONTINUE
	trim(all)
	argbreak(all,arg,charsmax(arg),rest,charsmax(rest))
	trim(rest)
	switch(what)
	{
		case 1: bring(id,arg)
		case 2: go_to(id,arg)
		case 3: send_back(id,arg)
		case 4: hold_him(id,arg,rest)
		case 5: release(id,arg)
	}
	return PLUGIN_HANDLED
}

// Whether he is in the world, where he can be moved from and to; else who asked is told why not
bool:in_world(id,p)
{
	new name[33],map[64]
	get_user_name(p,name,charsmax(name))
	get_mapname(map,charsmax(map))
	if(!is_user_alive(p) || pev(p,pev_iuser1))
		say(id,"%s is not alive.",p == id ? "Your character" : name)
	else if(!is_user_bot(p) && (!ARP_PlayerReady(p) || ask("H9Central_AtScreen","ARP_H9Central.amxx",p)))
		say(id,"%s has no character in play yet.",p == id ? "You" : name)
	else if(h9_vacuum_shiponly(map))
		say(id,"Not in open space: the way there is by ship.")
	else if(ask("H9Ships_Riding","ARP_H9Ships.amxx",p) || ask("H9Ships_Bringing","ARP_H9Ships.amxx",p))
		say(id,"A ship is taking %s aboard right now.",p == id ? "you" : name)
	else
		return true
	return false
}

bool:move_beside(id,p,to)
{
	new Float:at[3],Float:ang[3],Float:spot[3],name[33]
	if(!in_world(id,p) || !in_world(id,to))
		return false
	get_user_name(p,name,charsmax(name))
	if(ask("H9Mech_Eject","ARP_H9Mech.amxx",p) < 0)
	{
		say(id,"%s cannot climb out of the mech there.",p == id ? "You" : name)
		return false
	}
	pev(to,pev_origin,at)
	pev(to,pev_v_angle,ang)
	if(!spot_beside(p,at,ang[1],spot))
	{
		say(id,"There is no free place beside %s: nobody was moved.",to == id ? "you" : "that player")
		return false
	}
	pev(p,pev_origin,g_BackAt[p])
	g_Back[p] = true
	put(p,spot)
	return true
}

put(p,const Float:at[3])
{
	new Float:from[3]
	pev(p,pev_origin,from)
	engfunc(EngFunc_SetOrigin,p,at)
	set_pev(p,pev_velocity,Float:{0.0,0.0,0.0})
	set_pev(p,pev_basevelocity,Float:{0.0,0.0,0.0})
	set_pev(p,pev_flFallVelocity,0.0)
	g_At[p][0] = at[0]
	g_At[p][1] = at[1]
	g_At[p][2] = at[2]
	if(runs("ARP_H9Beam.amxx") && callfunc_begin("H9Beam_Moved","ARP_H9Beam.amxx") == 1)
	{
		callfunc_push_int(p)
		callfunc_push_float(from[0])
		callfunc_push_float(from[1])
		callfunc_push_float(from[2])
		callfunc_end()
	}
}

bring(id,const arg[])
{
	new p = may(id) ? who(id,arg) : 0,name[33]
	if(!p)
		return
	if(p == id)
	{
		say(id,"That is you.")
		return
	}
	if(!move_beside(id,p,id))
		return
	get_user_name(p,name,charsmax(name))
	say(id,"%s is beside you now. /sendback takes them back.",name)
	say(p,"An admin has brought you here.")
	log_use(id,"brought",p)
}

go_to(id,const arg[])
{
	new p = may(id) ? who(id,arg) : 0
	if(!p)
		return
	if(p == id)
	{
		say(id,"That is you.")
		return
	}
	if(!move_beside(id,id,p))
		return
	say(id,"You are beside them now. /sendback with your own name takes you back.")
	log_use(id,"went to",p)
}

send_back(id,const arg[])
{
	new p = may(id) ? who(id,arg) : 0,name[33],Float:at[3]
	if(!p)
		return
	get_user_name(p,name,charsmax(name))
	if(!g_Back[p])
	{
		say(id,"%s was not moved by an admin on this map.",name)
		return
	}
	if(!in_world(id,p))
		return
	if(ask("H9Mech_Eject","ARP_H9Mech.amxx",p) < 0)
	{
		say(id,"%s cannot climb out of the mech there.",name)
		return
	}
	at[0] = g_BackAt[p][0]
	at[1] = g_BackAt[p][1]
	at[2] = g_BackAt[p][2]
	// somebody stands there now, or he had crouched there: the free place beside it
	if(!spot_free(p,at) && !spot_beside(p,g_BackAt[p],0.0,at))
	{
		say(id,"The place where %s was is not free now.",name)
		return
	}
	g_Back[p] = false
	put(p,at)
	if(p != id)
		say(p,"An admin has sent you back to where you were.")
	say(id,"%s is back where they were.",p == id ? "Your character" : name)
	log_use(id,"sent back",p)
}

// ---------------------------------------------------------------------------------------------------------------------- holding

hold_him(id,const arg[],const why[])
{
	new p = may(id) ? who(id,arg) : 0,name[33],h[HOLD],mins = max(0,get_pcvar_num(p_Max))
	if(!p)
		return
	get_user_name(p,name,charsmax(name))
	if(is_user_bot(p))
	{
		say(id,"%s is a bot.",name)
		return
	}
	if(p == id || admin(p))
	{
		say(id,p == id ? "You do not hold yourself." : "An admin does not hold another admin.")
		return
	}
	new key[KEY_LEN]
	key_of(p,key)
	h[H_UNTIL] = mins ? get_systime() + mins * 60 : 0
	get_user_name(id,h[H_BY],charsmax(h[H_BY]))
	copy(h[H_WHY],charsmax(h[H_WHY]),why)
	replace_all(h[H_WHY],charsmax(h[H_WHY]),"^"","'")
	replace_all(h[H_WHY],charsmax(h[H_WHY]),"%","")
	if(!TrieKeyExists(g_Holds,key))
		ArrayPushString(g_HoldKeys,key)
	TrieSetArray(g_Holds,key,h,sizeof h)
	holds_write()
	copy(g_HeldKey[p],KEY_LEN - 1,key)
	hold_on(p)
	if(mins)
		say(id,"%s is held, for %d minutes at most. /release lets them go.",name,mins)
	else
		say(id,"%s is held until /release.",name)
	log_use(id,"holds",p,h[H_WHY])
}

release(id,const arg[])
{
	new p = may(id) ? who(id,arg) : 0,name[33]
	if(!p)
		return
	get_user_name(p,name,charsmax(name))
	if(!g_Held[p])
	{
		say(id,"%s is not held.",name)
		return
	}
	hold_drop(g_HeldKey[p])
	hold_off(p)
	say(id,"%s is let go.",name)
	log_use(id,"let go",p)
}

// what a hold is kept under: his havoc9.org account, else his Steam ID, else his address
key_of(id,key[KEY_LEN])
{
	new acct = account(id)
	if(acct > 0)
	{
		formatex(key,KEY_LEN - 1,"a%d",acct)
		return
	}
	get_user_authid(id,key,KEY_LEN - 1)
	if(!key[0] || equal(key,"STEAM_ID_LAN") || equal(key,"STEAM_ID_PENDING") || equal(key,"VALVE_ID_LAN") || equal(key,"UNKNOWN") || equal(key,"HLTV"))
		get_user_ip(id,key,KEY_LEN - 1,1)
}

hold_on(id)
{
	if(!g_Held[id])
	{
		g_Fx[id] = pev(id,pev_renderfx)
		g_FxMode[id] = pev(id,pev_rendermode)
		pev(id,pev_renderamt,g_FxAmt[id])
		pev(id,pev_rendercolor,g_FxColor[id])
	}
	g_Held[id] = true
	g_Told[id] = 0.0
	pev(id,pev_origin,g_At[id])
	pev(id,pev_health,g_Health[id])
	banner(id)
}

hold_off(id)
{
	if(!g_Held[id])
		return
	g_Held[id] = false
	g_HeldKey[id][0] = 0
	if(!is_user_connected(id))
		return
	if(is_user_alive(id) && !pev(id,pev_iuser1))
	{
		set_pev(id,pev_movetype,MOVETYPE_WALK)
		set_pev(id,pev_takedamage,DAMAGE_AIM)
		set_pev(id,pev_renderfx,g_Fx[id])
		set_pev(id,pev_rendermode,g_FxMode[id])
		set_pev(id,pev_renderamt,g_FxAmt[id])
		set_pev(id,pev_rendercolor,g_FxColor[id])
	}
	h9vgui_notice(id,"arpadmin.held",H9V_NOTICE_BANNER,"YOU ARE FREE TO GO",3.0,0.5,150,220,150,-1.0,0.2)
}

banner(id)
{
	new h[HOLD],text[128]
	if(!TrieGetArray(g_Holds,g_HeldKey[id],h,sizeof h))
		return
	formatex(text,charsmax(text),"HELD BY AN ADMIN%s%s",h[H_WHY][0] ? "^n" : "",h[H_WHY])
	h9vgui_notice(id,"arpadmin.held",H9V_NOTICE_BANNER,text,6.0,0.3,130,180,255,-1.0,0.2)
	g_Told[id] = get_gametime()
}

// Once a second: who is due to be held (he came back, or his account was proved a moment ago), who is not any more, and the banner
public Tick()
{
	new h[HOLD],key[KEY_LEN],now = get_systime(),bool:any = ArraySize(g_HoldKeys) > 0
	if(!any)
		return
	for(new i = ArraySize(g_HoldKeys) - 1;i >= 0;i--)
	{
		ArrayGetString(g_HoldKeys,i,key,KEY_LEN - 1)
		if(TrieGetArray(g_Holds,key,h,sizeof h) && (!h[H_UNTIL] || now < h[H_UNTIL]) && get_pcvar_num(p_On))
			continue
		for(new id = 1;id <= get_maxplayers();id++)
			if(g_Held[id] && equal(g_HeldKey[id],key))
				hold_off(id)
		if(get_pcvar_num(p_On))
		{
			log_amx("[arp_h9_admin] the hold of %s has run out",key)
			hold_drop(key)
		}
	}
	if(!get_pcvar_num(p_On))
		return
	for(new id = 1;id <= get_maxplayers();id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue
		if(g_Held[id])
		{
			if(get_gametime() - g_Told[id] >= 5.0 || get_gametime() < g_Told[id])
				banner(id)
			continue
		}
		key_of(id,key)
		if(TrieKeyExists(g_Holds,key))
		{
			copy(g_HeldKey[id],KEY_LEN - 1,key)
			hold_on(id)
			log_amx("[arp_h9_admin] %s is here again and held",key)
		}
	}
}

// ARP_H9Central and others (callfunc): whether an admin holds him
public H9Admin_Held(id)
	return id >= 1 && id <= MAX_PLAYERS && g_Held[id] ? 1 : 0

// ---------------------------------------------------------------------------------------------------------------------- what held means

public FwCmdStart(id,uc,seed)
{
	#pragma unused seed
	if(id < 1 || id > MAX_PLAYERS || !g_Held[id])
		return FMRES_IGNORED
	set_uc(uc,UC_Buttons,0)
	set_uc(uc,UC_Impulse,0)
	set_uc(uc,UC_WeaponSelect,0)
	set_uc(uc,UC_ForwardMove,0.0)
	set_uc(uc,UC_SideMove,0.0)
	set_uc(uc,UC_UpMove,0.0)
	return FMRES_HANDLED
}

public FwPreThink(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Held[id] || !is_user_alive(id) || pev(id,pev_iuser1))
		return FMRES_IGNORED

	new Float:at[3],Float:health
	pev(id,pev_origin,at)
	// a spawn has put him somewhere: he is held there. A push is undone
	if(get_distance_f(at,g_At[id]) > 64.0)
	{
		g_At[id][0] = at[0]
		g_At[id][1] = at[1]
		g_At[id][2] = at[2]
	}
	else if(pev(id,pev_flags) & FL_ONGROUND || pev(id,pev_movetype) == MOVETYPE_NONE)
	{
		if(get_distance_f(at,g_At[id]) > 0.5)
			engfunc(EngFunc_SetOrigin,id,g_At[id])
		set_pev(id,pev_movetype,MOVETYPE_NONE)
		set_pev(id,pev_velocity,Float:{0.0,0.0,0.0})
	}
	else
	{
		// he was in the air: he comes down first
		g_At[id][0] = at[0]
		g_At[id][1] = at[1]
		g_At[id][2] = at[2]
	}
	set_pev(id,pev_takedamage,DAMAGE_NO)
	pev(id,pev_health,health)
	if(health < g_Health[id])
		set_pev(id,pev_health,g_Health[id]) // hunger, and msscript's monsters, take it without the game's damage
	else
		g_Health[id] = health
	set_pev(id,pev_renderfx,GLOW)
	set_pev(id,pev_rendermode,kRenderNormal)
	set_pev(id,pev_renderamt,24.0)
	set_pev(id,pev_rendercolor,Float:{60.0,140.0,255.0})
	return FMRES_IGNORED
}

public Hurt(victim,inflictor,attacker,Float:damage,bits)
{
	#pragma unused inflictor,attacker,damage,bits
	return victim >= 1 && victim <= MAX_PLAYERS && g_Held[victim] ? HAM_SUPERCEDE : HAM_IGNORED
}

// Apollo RP's own doings: items, doors, NPCs, the search of another, M
public ARP_Event(name[],data[],len)
{
	#pragma unused len
	if(!equal(name,"Item_",5) && !equal(name,"Property_",9) && !equal(name,"NPC_Use") && !equal(name,"Player_Use") && !equal(name,"Menu_Display") && !equal(name,"Container_Use"))
		return PLUGIN_CONTINUE
	new id = data[0]
	return id >= 1 && id <= MAX_PLAYERS && g_Held[id] ? PLUGIN_HANDLED : PLUGIN_CONTINUE
}

// What he types: he may talk. The commands of the game's and the plugins' that do something are not taken from him; what his game says of itself ("_...") is
public client_command(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Held[id])
		return PLUGIN_CONTINUE

	new cmd[32],text[8]
	read_argv(0,cmd,charsmax(cmd))
	if(equal(cmd,"say",3))
	{
		read_args(text,charsmax(text))
		remove_quotes(text)
		// chat commands do something; talking out of character, and an action in words, do not
		if(text[0] != '/' || equali(text,"/ooc ",5) || equali(text,"/me ",4) || equal(text,"//",2))
			return PLUGIN_CONTINUE
		say(id,"Not while an admin holds you.")
		return PLUGIN_HANDLED
	}
	static const no[][] = {"menuselect","drop","use","kill","jointeam","changeteam","joinclass","spectate","specmode","respawn","buy","lastinv","weapon_","h9ctx","h9inv","h9fac",
		"h9bank","h9shop","h9rank","h9_logout","h9_gate","arp_","ts_","ms_","st_","objective","amx_menu"}
	for(new i;i < sizeof no;i++)
		if(equali(cmd,no[i],strlen(no[i])))
			return PLUGIN_HANDLED
	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- the file

hold_drop(const key[])
{
	new was[KEY_LEN],k[KEY_LEN]
	copy(was,charsmax(was),key)
	TrieDeleteKey(g_Holds,was)
	for(new i = ArraySize(g_HoldKeys) - 1;i >= 0;i--)
	{
		ArrayGetString(g_HoldKeys,i,k,KEY_LEN - 1)
		if(equal(k,was))
			ArrayDeleteItem(g_HoldKeys,i)
	}
	holds_write()
}

// a line each: "<key>" <until> "<admin>" "<reason>"
holds_read()
{
	get_datadir(g_File,charsmax(g_File))
	add(g_File,charsmax(g_File),"/arp_h9_admin_holds.txt")
	new f = fopen(g_File,"rt"),line[192],key[KEY_LEN],until[16],h[HOLD],now = get_systime()
	if(!f)
		return
	while(!feof(f))
	{
		line[0] = 0
		fgets(f,line,charsmax(line))
		trim(line)
		if(parse(line,key,charsmax(key),until,charsmax(until),h[H_BY],charsmax(h[H_BY]),h[H_WHY],charsmax(h[H_WHY])) < 2 || !key[0])
			continue
		h[H_UNTIL] = str_to_num(until)
		if(h[H_UNTIL] && h[H_UNTIL] <= now)
			continue
		if(!TrieKeyExists(g_Holds,key))
			ArrayPushString(g_HoldKeys,key)
		TrieSetArray(g_Holds,key,h,sizeof h)
	}
	fclose(f)
}

holds_write()
{
	new count = ArraySize(g_HoldKeys),key[KEY_LEN],h[HOLD]
	if(!count)
	{
		if(file_exists(g_File))
			delete_file(g_File)
		return
	}
	new f = fopen(g_File,"wt")
	if(!f)
	{
		log_amx("[arp_h9_admin] %s cannot be written: the holds end with this map",g_File)
		return
	}
	for(new i;i < count;i++)
	{
		ArrayGetString(g_HoldKeys,i,key,KEY_LEN - 1)
		if(!TrieGetArray(g_Holds,key,h,sizeof h))
			continue
		replace_all(h[H_BY],charsmax(h[H_BY]),"^"","'")
		fprintf(f,"^"%s^" %d ^"%s^" ^"%s^"^n",key,h[H_UNTIL],h[H_BY],h[H_WHY])
	}
	fclose(f)
}
