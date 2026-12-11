#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Items>
#include <ApolloRP_Events>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Cloak>
#include <ApolloRP_H9Teams>

// H9: ARP_H9Cloak -- the Cloaking Device, an item that makes its wearer a faint shimmer whom RCBot's bots neither look for nor attack (arp_h9_cloak 1; docs\ARP_CLOAK.txt).
//
// Using the item, /cloak or the command arp_cloak switches it on and off. It lasts arp_h9_cloak_time seconds and is ready again arp_h9_cloak_wait seconds after it ended. Damage ends
// it, dealt or taken, and so do death, cuffs, jail and the loss of the item. It is not used up.
//
// THE LOOK, the sounds and the silent steps are those of the Recon's .cloak (ts_matchmode), which works only in a live round of the match mode.
//
// THE BOTS: the wearer is in arp_h9_wanted_spare, the players whom no bot attacks (rcbot-patch CHANGE 20). ARP_H9Wanted writes it and asks h9_cloaked; where that plugin does not run,
// this one writes it. The Recon's way, EF_NODRAW while RCBot thinks, is not used: msscript takes a player who has it for one who is not playing.
//
// DAMAGE: the game's own comes by Ham_TakeDamage. What a monster of msscript's does is seen by the health that is lost, or by ARP_H9_ShieldHit when combat shielding took it; what the
// wearer does to a monster, msscript says with arp_h9_cloak_end.
//
// THE SCANNING DEVICE (arp_h9_scan 1), the Officer's .scan of the match modes as an item, sold by the black markets: using it, /scan or arp_scan shows up every cloaked player within
// arp_h9_scan_radius units who is not of the scanner's own side (a Proletarian's side is nobody's but his own) for arp_h9_scan_time seconds, and it is ready again arp_h9_scan_wait seconds
// later (whoever joins waits that long too). A shown-up player keeps his cloak, its time running on, but wears a blue glow in full view instead of the shimmer: the bots, the guards and
// msscript's monsters see him (his look is no cloak's look then, h9_cloaked), and so does everybody. It is not used up.

#define CL_BEAT 0.1

new const g_OnSound[][] = {"cloak.wav","cloak2.wav"}
new const g_OffSound[][] = {"uncloak.wav","uncloak2.wav"}
new const g_Loud[][] = {"pain","die","drown","swim","wade","water","ladder","breathe","fall"}     // player/pl_ sounds that are no steps

new p_On
new p_Time
new p_Wait
new p_Opacity
new p_Spare
new p_Scan
new p_ScanRadius
new p_ScanTime
new p_ScanWait
new g_ScanKind                           // the scanning device's item number
new bool:g_ScanSound                     // sound/scan.wav is there
new g_Beam                               // the scan's ring
new bool:g_Ready                         // the sounds are precached
new g_Kind                               // the item's number

new bool:g_On[MAX_PLAYERS + 1]
new Float:g_From[MAX_PLAYERS + 1]
new Float:g_Next[MAX_PLAYERS + 1]        // when it may be switched on again
new Float:g_Health[MAX_PLAYERS + 1]
new g_Worn                               // how many are on
new g_List[128]                          // what this plugin wrote into arp_h9_wanted_spare
new Float:g_ScanNext[MAX_PLAYERS + 1]    // when he may scan again
new Float:g_Seen[MAX_PLAYERS + 1]        // until when a scan shows him up, cloak and all; 0: not shown up

public plugin_precache()
{
	if(h9_cfg_num("arp_h9_scan",0) && file_exists("sound/scan.wav",true))
	{
		precache_sound("scan.wav")
		g_ScanSound = true
	}
	if(h9_cfg_num("arp_h9_scan",0))
		g_Beam = precache_model("sprites/laserbeam.spr")

	if(!h9_cfg_num("arp_h9_cloak",0))
		return

	new path[64]
	for(new i;i < 4;i++)
	{
		formatex(path,charsmax(path),"sound/%s",i < 2 ? g_OnSound[i] : g_OffSound[i - 2])
		if(!file_exists(path,true))
		{
			log_amx("[ARP] cloaking device: %s is missing: nobody can switch one on.",path)
			return
		}
	}
	for(new i;i < 2;i++)
	{
		precache_sound(g_OnSound[i])
		precache_sound(g_OffSound[i])
	}

	g_Ready = true
}

public plugin_init()
{
	register_plugin("ARP - H9 Cloak","1.0","HAVOC 9")

	p_On = register_cvar("arp_h9_cloak","0")
	p_Time = register_cvar("arp_h9_cloak_time","30")
	p_Wait = register_cvar("arp_h9_cloak_wait","30")
	p_Opacity = register_cvar("arp_h9_cloak_opacity","10")
	p_Spare = register_cvar("arp_h9_wanted_spare","",FCVAR_SPONLY)
	p_Scan = register_cvar("arp_h9_scan","0")
	p_ScanRadius = register_cvar("arp_h9_scan_radius","1024")
	p_ScanTime = register_cvar("arp_h9_scan_time","10")
	p_ScanWait = register_cvar("arp_h9_scan_wait","30")

	ARP_RegisterCmd("arp_cloak","CmdCloak","- switches your cloaking device on or off")
	ARP_RegisterChat("/cloak","CmdCloak","- switches your cloaking device on or off")
	ARP_RegisterCmd("arp_scan","CmdScan","- your scanning device shows up the cloaked people near you")
	ARP_RegisterChat("/scan","CmdScan","- your scanning device shows up the cloaked people near you")
	ARP_RegisterEvent("Player_Cuffed","EventHeld")
	ARP_RegisterEvent("Player_Jail","EventHeld")
	ARP_RegisterEvent("HUD_Render","EventHud")
	register_srvcmd("arp_h9_cloak_end","CmdEnd")
	register_srvcmd("arp_h9_cloak_list","CmdList")

	RegisterHam(Ham_TakeDamage,"player","Hurt")
	register_forward(FM_EmitSound,"Sound")

	set_task(CL_BEAT,"Tick",_,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Cloak","1.0","HAVOC 9","The cloaking device")

public ARP_Error(const Reason[])
	pause("d")

public ARP_RegisterItems()
{
	if(h9_cfg_num("arp_h9_cloak",0))
		g_Kind = ARP_RegisterItem("Cloaking Device","Cloak","Hides you from soldiers and citizens. Use it: on or off. Highly illegal.",0)
	if(h9_cfg_num("arp_h9_scan",0))
		g_ScanKind = ARP_RegisterItem("Scanning Device","Scan","Shows up the cloaked people near you, for everybody to see, for a few seconds. Use it to scan.",0)
}

// ---------------------------------------------------------------------------------------------------------------------- on and off

// the item's handler: the core calls it when the player uses one
public Cloak(id,item)
{
	if(!is_user_alive(id))
		return

	if(g_On[id])
	{
		end(id,"Your cloak is off.")
		return
	}
	if(!get_pcvar_num(p_On) || !g_Ready)
	{
		ARP_ClientPrint(id,"The cloaking device does not work here.")
		return
	}

	new Float:now = get_gametime()
	if(now < g_Next[id])
	{
		ARP_ClientPrint(id,"Your cloaking device is recharging: %d more seconds.",floatround(g_Next[id] - now,floatround_ceil))
		return
	}

	g_On[id] = true
	g_Worn++
	g_From[id] = now
	pev(id,pev_health,g_Health[id])
	look(id)
	show(id,g_OnSound[random(2)])
	publish()

	ARP_ClientPrint(id,"You are cloaked. Dealing or taking damage ends it.")
}

// /cloak: as if he used the item, so that whatever keeps him from using one keeps him from this
public CmdCloak(id)
{
	if(!is_user_alive(id))
		return PLUGIN_HANDLED

	if(!g_Kind || ARP_GetUserItemNum(id,g_Kind) < 1)
		ARP_ClientPrint(id,"You have no cloaking device.")
	else
		ARP_UserUseItem(id,g_Kind)

	return PLUGIN_HANDLED
}

look(id)
{
	if(g_Seen[id] > 0.0)
	{
		shown(id)
		return
	}
	set_pev(id,pev_rendermode,H9_CLOAK_MODE)
	set_pev(id,pev_renderamt,floatclamp(get_pcvar_float(p_Opacity),1.0,255.0))
	set_pev(id,pev_renderfx,kRenderFxNone)
	set_pev(id,pev_rendercolor,H9_CLOAK_COLOUR)
	cuffs(id,true)
}

// the handcuffs over his head (ARP_JailMod) are hidden with him
cuffs(id,bool:hide)
{
	new ent = -1
	while((ent = engfunc(EngFunc_FindEntityByString,ent,"classname","h9_cuffed")) > 0)
		if(pev(ent,pev_aiment) == id)
		{
			new now = pev(ent,pev_effects),want = hide ? now | EF_NODRAW : now & ~EF_NODRAW
			if(now != want)
				set_pev(ent,pev_effects,want)
		}
}

// shown up by a scan: in full view with a blue glow, a colour that is no cloak's (h9_cloaked is false for it)
shown(id)
{
	new Float:glow[3] = {0.0,90.0,255.0}
	set_pev(id,pev_rendermode,kRenderNormal)
	set_pev(id,pev_renderamt,16.0)
	set_pev(id,pev_renderfx,kRenderFxGlowShell)
	set_pev(id,pev_rendercolor,glow)
	cuffs(id,false)
}

plain(id)
{
	new Float:none[3]
	set_pev(id,pev_rendermode,kRenderNormal)
	set_pev(id,pev_renderamt,255.0)
	set_pev(id,pev_renderfx,kRenderFxNone)
	set_pev(id,pev_rendercolor,none)
}

// the sound and the blue light that tell of both
show(id,const sound[])
{
	new Float:at[3]
	pev(id,pev_origin,at)
	emit_sound(id,CHAN_AUTO,sound,VOL_NORM,ATTN_NORM,0,PITCH_NORM)

	message_begin(MSG_BROADCAST,SVC_TEMPENTITY)
	write_byte(TE_DLIGHT)
	write_coord(floatround(at[0]))
	write_coord(floatround(at[1]))
	write_coord(floatround(at[2]) + 36)
	write_byte(40)
	write_byte(100)
	write_byte(180)
	write_byte(255)
	write_byte(18)
	write_byte(8)
	message_end()
}

// without a word it ends without a sound and a light too
end(id,const why[] = "")
{
	if(!g_On[id])
		return

	g_On[id] = false
	g_Worn--
	g_Seen[id] = 0.0
	g_Next[id] = get_gametime() + floatmax(get_pcvar_float(p_Wait),0.0)
	if(is_user_connected(id))
	{
		plain(id)
		cuffs(id,false)
		if(why[0])
		{
			show(id,g_OffSound[random(2)])
			ARP_ClientPrint(id,"%s",why)
		}
	}
	publish()
}

// ---------------------------------------------------------------------------------------------------------------------- what ends it

public Hurt(id,inflictor,by,Float:damage,bits)
{
	if(!g_Worn || damage <= 0.0)
		return

	if(id >= 1 && id <= MAX_PLAYERS)
		end(id,"You were hit: your cloak is off.")

	if(by > MAX_PLAYERS && pev_valid(by))
		by = pev(by,pev_owner)
	if(by >= 1 && by <= MAX_PLAYERS && by != id)
		end(by,"You attacked: your cloak is off.")
}

// ARP_H9Shielding: his combat shielding took something, whoever did it
public ARP_H9_ShieldHit(id)
	end(id,"You were hit: your cloak is off.")

// msscript: arp_h9_cloak_end <slot>, he hurt a monster
public CmdEnd()
{
	new text[12]
	read_argv(1,text,11)
	new id = str_to_num(text)
	if(id >= 1 && id <= MAX_PLAYERS)
		end(id,"You attacked: your cloak is off.")

	return PLUGIN_HANDLED
}

public EventHeld(Name[],Data[],Len)
{
	#pragma unused Len

	if(Data[0] >= 1 && Data[0] <= MAX_PLAYERS && (equali(Name,"Player_Jail") || Data[2]))
		end(Data[0],"You are held: your cloak is off.")

	return PLUGIN_CONTINUE
}

public ARP_H9_ItemCount(id,item,old,num)
	if(id >= 1 && id <= MAX_PLAYERS && item == g_Kind && num < 1)
		end(id,"Your cloaking device is gone: your cloak is off.")

public Tick()
{
	new Float:now = get_gametime(),Float:health,Float:time = get_pcvar_float(p_Time),on = get_pcvar_num(p_On)
	for(new id = 1;g_Worn && id <= MAX_PLAYERS;id++)
	{
		if(!g_On[id])
			continue

		if(!is_user_alive(id))
		{
			end(id)
			continue
		}

		pev(id,pev_health,health)
		if(health < g_Health[id])
			end(id,"You were hit: your cloak is off.")
		else if(time > 0.0 && now - g_From[id] >= time)
			end(id,"Your cloak has run out.")
		else if(!on || ARP_GetUserItemNum(id,g_Kind) < 1)
			end(id,"Your cloak is off.")
		else if(g_Seen[id] > 0.0 && now >= g_Seen[id])
		{
			g_Seen[id] = 0.0         // the scan has passed: the shimmer again
			look(id)
			publish()
			ARP_ClientPrint(id,"The scan has passed: you are cloaked again.")
		}
		else if(g_Seen[id] > 0.0)
			shown(id)                // something else gave him a look of its own
		else if(!h9_cloaked(id))
			look(id)                 // something else gave him a look of its own
		if(g_On[id] && g_Seen[id] <= 0.0)
			cuffs(id,true)           // put on him since

		g_Health[id] = health
	}

	// a look that was kept by another plugin while the cloak was on, and given back after it
	static beat
	if(g_Ready && ++beat % 5 == 0)
		for(new id = 1;id <= MAX_PLAYERS;id++)
			if(!g_On[id] && is_user_alive(id) && h9_cloaked(id) && !match_mode())
				plain(id)
}

// a Recon of the match mode has the same look
bool:match_mode()
{
	static cvar
	if(!cvar)
		cvar = get_cvar_pointer("tsm_enabled")

	return cvar && get_pcvar_num(cvar)
}

public Sound(id,channel,const sample[])
{
	if(!g_Worn || id < 1 || id > MAX_PLAYERS || !g_On[id] || !equali(sample,"player/pl_",10))
		return FMRES_IGNORED

	for(new i;i < sizeof g_Loud;i++)
		if(containi(sample,g_Loud[i]) != -1)
			return FMRES_IGNORED

	return FMRES_SUPERCEDE
}

public client_putinserver(id)
{
	forget(id)
	g_ScanNext[id] = get_gametime() + floatmax(get_pcvar_float(p_ScanWait),0.0)
}

public client_disconnected(id)
{
	end(id)
	forget(id)
}

// whoever joins waits as after a cloak, so that leaving and coming back is no way round it
forget(id)
{
	g_On[id] = false
	g_Seen[id] = 0.0
	g_Next[id] = get_gametime() + floatmax(get_pcvar_float(p_Wait),0.0)
}

// ---------------------------------------------------------------------------------------------------------------------- the scanning device

// the item's handler: the core calls it when the player uses one
public Scan(id,item)
{
	if(!is_user_alive(id))
		return
	if(!get_pcvar_num(p_Scan))
	{
		ARP_ClientPrint(id,"The scanning device does not work here.")
		return
	}

	new Float:now = get_gametime()
	if(now < g_ScanNext[id])
	{
		ARP_ClientPrint(id,"Your scanning device is recharging: %d more seconds.",floatround(g_ScanNext[id] - now,floatround_ceil))
		return
	}
	g_ScanNext[id] = now + floatmax(get_pcvar_float(p_ScanWait),0.0)

	new Float:at[3],Float:there[3],Float:radius = floatmax(get_pcvar_float(p_ScanRadius),0.0),Float:time = floatmax(get_pcvar_float(p_ScanTime),1.0)
	new side = ARP_H9_SideOf(id),found
	pev(id,pev_origin,at)
	if(g_ScanSound)
		emit_sound(id,CHAN_AUTO,"scan.wav",VOL_NORM,ATTN_NORM,0,PITCH_NORM)
	ring(at,radius)

	for(new other = 1;other <= MAX_PLAYERS;other++)
	{
		if(other == id || !g_On[other] || !is_user_alive(other))
			continue
		pev(other,pev_origin,there)
		if(get_distance_f(at,there) > radius)
			continue
		// his own side's: a Proletarian has none but himself, and without team play there are no sides
		new his = ARP_H9_SideOf(other)
		if(side && his == side && side != ARP_H9_TEAM_PROLETARIAN)
			continue

		g_Seen[other] = now + time
		shown(other)
		found++
		ARP_ClientPrint(other,"You were scanned: you are seen for %d seconds.",floatround(time))
	}

	if(found)
	{
		publish()
		ARP_ClientPrint(id,"Scan: %d cloaked %s shown up for %d seconds.",found,found == 1 ? "person" : "people",floatround(time))
	}
	else
		ARP_ClientPrint(id,"Scan: nothing cloaked near you.")
}

// /scan: as if he used the item
public CmdScan(id)
{
	if(!is_user_alive(id))
		return PLUGIN_HANDLED

	if(!g_ScanKind || ARP_GetUserItemNum(id,g_ScanKind) < 1)
		ARP_ClientPrint(id,"You have no scanning device.")
	else
		ARP_UserUseItem(id,g_ScanKind)

	return PLUGIN_HANDLED
}

// the scan's wave: a blue ring as wide as it reaches
ring(const Float:at[3],Float:radius)
{
	if(!g_Beam)
		return
	message_begin(MSG_BROADCAST,SVC_TEMPENTITY)
	write_byte(TE_BEAMCYLINDER)
	write_coord(floatround(at[0]))
	write_coord(floatround(at[1]))
	write_coord(floatround(at[2]) - 16)
	write_coord(floatround(at[0]))
	write_coord(floatround(at[1]))
	write_coord(floatround(at[2] + radius))
	write_short(g_Beam)
	write_byte(0)
	write_byte(0)
	write_byte(6)
	write_byte(8)
	write_byte(0)
	write_byte(40)
	write_byte(120)
	write_byte(255)
	write_byte(160)
	write_byte(0)
	message_end()
}

// ---------------------------------------------------------------------------------------------------------------------- the bots

// a plugin that is in the list and runs
bool:runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

// the players no bot attacks, as RCBot reads them once a second
publish()
{
	if(runs("ARP_H9Wanted.amxx"))
	{
		if(callfunc_begin("H9Wanted_Publish","ARP_H9Wanted.amxx") == 1)
			callfunc_end()
		return
	}

	new list[128],n
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(g_On[id] && g_Seen[id] <= 0.0)
			n += formatex(list[n],charsmax(list) - n,"%s%d",n ? " " : "",id)

	if(!equal(list,g_List))
	{
		copy(g_List,charsmax(g_List),list)
		set_pcvar_string(p_Spare,list)
	}
}

public plugin_end()
	if(g_List[0])
		set_pcvar_string(p_Spare,"")

// ---------------------------------------------------------------------------------------------------------------------- what is shown

public EventHud(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(Data[1] != HUD_PRIM || id < 1 || id > MAX_PLAYERS || !g_On[id])
		return PLUGIN_CONTINUE

	new Float:time = get_pcvar_float(p_Time)
	if(time > 0.0)
		ARP_AddHudItem(id,HUD_PRIM,0,"Cloak: %d s",max(floatround(g_From[id] + time - get_gametime(),floatround_ceil),0))
	else
		ARP_AddHudItem(id,HUD_PRIM,0,"Cloak: on")

	return PLUGIN_CONTINUE
}

public CmdList()
{
	new spare[128]
	get_pcvar_string(p_Spare,spare,charsmax(spare))
	server_print("cloak: arp_h9_cloak %d, ready %d, item %d, %d on, spared ^"%s^"",get_pcvar_num(p_On),g_Ready ? 1 : 0,g_Kind,g_Worn,spare)
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id))
			server_print("  player %d: %s, cloaked look %d, wait %.1f",id,g_On[id] ? "on" : "off",h9_cloaked(id) ? 1 : 0,floatmax(g_Next[id] - get_gametime(),0.0))

	return PLUGIN_HANDLED
}
