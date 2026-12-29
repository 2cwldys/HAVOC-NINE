#include <amxmodx>
#include <amxmisc>
#include <engine>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <tsfun>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Wanted>
#include <ApolloRP_H9Cover>

#define MAX_JAILS 20
#define ITEMS_PER_MENU 6


#define ON_CHECK(%1) if(!get_pcvar_num(p_Mode)) return %1

new Class:g_Class[MAX_PLAYERS + 1]

new p_Reconnect
new p_Death
new p_Mode
new p_Distance
new p_Table

new g_JailNames[MAX_JAILS][33]
new Float:g_JailOrigins[MAX_JAILS][3]
new g_JailCommands[MAX_JAILS][32]
// H9: a jail's own controls in the map, each one optional (jailmod.ini): its cage, the door that
// shuts it; what opens and shuts it, fired to shut the cage on whoever is jailed there and to open
// it for whoever is freed; the glass door in the cage, which what opens and shuts the cage moves
// with it; and the panel police use to open and shut it by hand. The panel and the glass door are
// doors of the locked property g_JailProperty, which only police may use
new g_JailCage[MAX_JAILS][33]
new g_JailToggle[MAX_JAILS][33]
new g_JailPanel[MAX_JAILS][33]
new g_JailDoor[MAX_JAILS][33]
new g_JailProperty[] = "h9_jail"
new g_JailNum
// H9: an adventure map: msscript takes the weapons out of a cuffed player's hands there, and gives them back
new bool:g_Adventure

new g_Menu[] = "JailModMenu"
new g_Keys

new g_MenuPage[MAX_PLAYERS + 1]

new g_Died[MAX_PLAYERS + 1]

new g_Flag

new Float:g_MaxSpeed[MAX_PLAYERS + 1]

new g_PluginEnd

// H9: the item Cuffs (0 when arp_h9_restraints is off): police cuff with /cuff and need none, anyone else needs one, which the cuffing uses up
new g_Cuffs
new g_CuffItem[MAX_PLAYERS + 1]                 // the cuffs on him were put on with an item: whoever frees him is given them back
new g_CuffKeep[MAX_PLAYERS + 1]                 // the cuffs of a patrol (H9_CuffSet): he keeps what he holds, and they are not saved with him

// H9: the handcuff symbol over the head of a cuffed player (arp_h9_cuffsprite). A sprite that follows a player is drawn at his origin, so the
// sprite file has the height in its frame (modelling\arpicons\make_cuffed_sprite.py); the scale here is the one it was made for
new g_CuffIcon[MAX_PLAYERS + 1]
new g_CuffIconModel[] = "sprites/h9_cuffed.spr"
new g_CuffIconIdx
new p_CuffSprite

public plugin_precache()
{
	arpvgui_precache()
	// H9: the symbol's sprite is precached unless arp.cfg says arp_h9_cuffsprite 0 (read from the file: the server executes arp.cfg after the precache, so a change to 1 needs a
	// map change): a client needs the file only when the symbol is on
	if(h9_cfg_num("arp_h9_cuffsprite",1) && file_exists(g_CuffIconModel))
		g_CuffIconIdx = precache_model(g_CuffIconModel)
}

public plugin_init()
{
	arpvgui_init("arpjail")

	new Map[32]
	get_mapname(Map,31)
	g_Adventure = equali(Map,"adv_",4) != 0

	ARP_RegisterEvent("HUD_Render","EventHudRender")
	ARP_RegisterEvent("Player_Cuffed","EventCuffed")
	ARP_RegisterEvent("Property_Use","EventPropertyUse")
	
	register_event("ResetHUD","EventResetHUD","be")
	register_event("DeathMsg","EventDeathMsg","a")
	
	p_Table = register_cvar("arp_jailmod_table","arp_jailusers")
	register_cvar("arp_h9_restraints","1")
	p_CuffSprite = register_cvar("arp_h9_cuffsprite","1")
	
	ARP_RegisterChat("/cuff","SayCuff","- cuffs the person you are looking at, and frees him if he is cuffed (police need no item; anyone else needs Cuffs)")
}

public ARP_Error(const Reason[])
	pause("d")

// H9: Cuffs exist as an item unless arp_h9_restraints is 0 (read from arp.cfg: the server runs it after the core's precache, where items are registered)
public ARP_RegisterItems()
{
	if(h9_cfg_num("arp_h9_restraints",1))
		g_Cuffs = ARP_RegisterItem("Cuffs","_Cuffs","Cuffs the person you look at; use them again to free him. Police need none: /cuff.",0)
}

public plugin_end()
	g_PluginEnd = 1

public client_putinserver(id)
{
	// can't possibly be in jail, so just stop now if user has access
	if(!is_user_connected(id) || ARP_IsCop(id) || !get_pcvar_num(p_Reconnect))
		return
	
	ON_CHECK()
	
	new Data[10],Authid[36],Table[33]
	get_user_authid(id,Authid,35)
	
	// H9: every bot has the authid BOT. One class for all of them would cuff them all together, and be closed for the rest when one leaves: each has its own, by its name
	if(is_user_bot(id))
	{
		new Name[32]
		get_user_name(id,Name,31)
		formatex(Authid,35,"BOT %s",Name)
		replace_all(Authid,35,"|"," ")
	}
	
	num_to_str(id,Data,9)
	
	get_pcvar_string(p_Table,Table,32)
	
	ARP_ClassLoad(Authid,"LoadHandle",Data,Table)
}

public LoadHandle(Class:class_id,const class[],data[])
{
	new id = str_to_num(data)
	g_Class[id] = class_id
	
	ARP_ClassSaveHook(class_id,"SaveHandle",data)
	
	if(is_user_alive(id))
		EventResetHUD(id)
}

// H9: whether the player is cuffed or in jail, as the HUD's "Cuffed" and "Jailed" lines decide it (ARP_Inventory asks before an exchange of goods and while one is open)
public H9_Restrained(id)
{
	// no p_Mode: this plugin is paused
	if(id < 1 || id > MAX_PLAYERS || !p_Mode)
		return 0
	
	if(g_MaxSpeed[id])
		return 1
	
	new Mode = get_pcvar_num(p_Mode)
	if(!g_Class[id])
		return 0
	
	return (Mode == 1 && Proximity(id)) || (Mode == 2 && IsJailed(id)) ? 1 : 0
}

// H9: whether the player is cuffed, as /cuff decides whether it cuffs or frees him (not in jail: that is H9_Restrained's); ARP_H9Ctx's menu says Free to him and Cuff to any other
public H9_Cuffed(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	// the cuff flag is in the class that loads after he joins (and never with arp_jail_mode 0 or arp_jail_reconnect 0): IsCuffed on a class that is not loaded is a runtime error,
	// which callfunc hands on to the plugin that asked, so until the class is here the saved speed that cuffing sets stands for it
	if(!g_Class[id])
	{
		if(g_MaxSpeed[id])
			return 1

		return 0
	}

	return IsCuffed(id) ? 1 : 0
}

// H9: a patrol's cuffs on a player (On 1) and off him again (0), for ARP_H9Wanted (callfunc): his weapons stay with him, since the patrol takes the one it wants, he can use none of
// them meanwhile, and the cuffs do not come back with him when he leaves in them. Only its own cuffs are taken off. 1 when done.
public H9_CuffSet(Index,On)
{
	if(Index < 1 || Index > MAX_PLAYERS || !is_user_connected(Index))
		return 0

	if(On ? (g_MaxSpeed[Index] || !is_user_alive(Index)) : !g_CuffKeep[Index])
		return 0

	g_CuffKeep[Index] = On

	// he died in them: EventDeathMsg has taken them off
	if(!On && !g_MaxSpeed[Index])
		return 1

	new Data[3]
	Data[0] = Index
	Data[2] = On
	EventCuffed("",Data,3)

	return 1
}

// H9: the handcuff symbol: a sprite entity that follows the cuffed player (MOVETYPE_FOLLOW: his origin, whatever the offset), with the height in the
// sprite's own frame. Shown once whatever the number of times the cuffs are put on (a spawn does it again), taken down with the cuffs
H9_CuffIconShow(id)
{
	if(!g_CuffIconIdx || !get_pcvar_num(p_CuffSprite) || !is_user_alive(id))
		return
	if(g_CuffIcon[id] && is_valid_ent(g_CuffIcon[id]))
		return
	new Ent = create_entity("info_target")
	if(!Ent)
		return
	entity_set_string(Ent,EV_SZ_classname,"h9_cuffed")
	entity_set_model(Ent,g_CuffIconModel)
	entity_set_int(Ent,EV_INT_movetype,MOVETYPE_FOLLOW)
	entity_set_int(Ent,EV_INT_solid,SOLID_NOT)
	entity_set_edict(Ent,EV_ENT_aiment,id)
	entity_set_int(Ent,EV_INT_rendermode,kRenderNormal)
	// the client lights an alpha-test sprite whose renderamt is above 127, and the symbol is to read in a dark cell. It is drawn solid and unlit with a renderamt of 0 under a renderfx
	// that is not none: the client sets the renderamt of every kRenderNormal entity whose renderfx is none to 255 (CL_LinkPacketEntities), and kRenderFxNoDissipation does nothing to
	// a sprite that is not a glow. EF_FULLBRIGHT is no way to unlit: it is bit 27, the entity state carries the effects in 8 bits, and the client would be sent 255, which has
	// EF_NODRAW in it
	entity_set_int(Ent,EV_INT_renderfx,kRenderFxNoDissipation)
	entity_set_float(Ent,EV_FL_renderamt,0.0)
	entity_set_float(Ent,EV_FL_scale,0.7)
	g_CuffIcon[id] = Ent
}

H9_CuffIconHide(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return
	new Ent = g_CuffIcon[id]
	g_CuffIcon[id] = 0
	if(Ent && is_valid_ent(Ent))
	{
		new Classname[12]
		entity_get_string(Ent,EV_SZ_classname,Classname,11)
		if(equal(Classname,"h9_cuffed"))
			remove_entity(Ent)
	}
}

// what is kept with him, "cuff" or "jail"; nothing for a player whose class is not loaded: one who has just joined, or who joined as police
ClassPut(id,const Key[],Value)
	if(g_Class[id])
		ARP_ClassSetInt(g_Class[id],Key,Value)

IsCuffed(id)
	return g_Class[id] ? ARP_ClassGetInt(g_Class[id],"cuff") : 0

// H9: 0 also on a map without that jail: he is in it again on the map that has it
IsJailed(id)
{
	new Jail = g_Class[id] ? ARP_ClassGetInt(g_Class[id],"jail") : 0

	return Jail <= g_JailNum ? Jail : 0
}
	
public _Cuffs(id,ItemId)
	SayCuff(id,0,"")

public SayCuff(id,Mode,Args[])
{
	if(!is_user_alive(id))
	{
		client_print(id,print_chat,"[ARP] You must be alive to cuff.")
		return PLUGIN_HANDLED
	}
	
	// H9: the members of the faction that holds a town are its police (arp_h9_town_law)
	if(!h9_is_law(id))
	{
		// H9: anyone else cuffs with an item, and not while he is cuffed himself
		if(!g_Cuffs)
		{
			client_print(id,print_chat,"[ARP] You are not a cop.")
			return PLUGIN_HANDLED
		}
		if(g_MaxSpeed[id])
		{
			client_print(id,print_chat,"[ARP] You cannot do that while you are cuffed.")
			return PLUGIN_HANDLED
		}
		if(!ARP_GetUserItemNum(id,g_Cuffs))
		{
			client_print(id,print_chat,"[ARP] You are not a cop, and you have no Cuffs.")
			return PLUGIN_HANDLED
		}
	}
	
	new Index,Body
	get_user_aiming(id,Index,Body,200)
	
	if(!Index || !is_user_alive(Index))
		return PLUGIN_HANDLED
	
	// H9: police of another side are no police to the law of a town
	if(ARP_IsCop(Index) && (!h9_town_law(id) || ARP_H9_SideOf(Index) == ARP_H9_SideOf(id)))
	{
		client_print(id,print_chat,"[ARP] You cannot cuff other cops.")
		return PLUGIN_HANDLED
	}
	
	new Data[3]
	Data[0] = Index
	Data[1] = id
	Data[2] = !H9_Cuffed(Index)
	
	g_Flag = 1
	
	if(ARP_CallEvent("Player_Cuffed",Data,3))
		return PLUGIN_HANDLED
	
	g_Flag = 0
	
	EventCuffed("",Data,3)
	
	return PLUGIN_HANDLED
}

public EventCuffed(Name[],Data[],Len)
{
	if(g_Flag)
		return PLUGIN_CONTINUE
	
	new Index = Data[0],id = Data[1],Cuffed = Data[2]
	
	if(!Cuffed)
	{
		entity_set_float(Index,EV_FL_maxspeed,g_MaxSpeed[Index])
		g_MaxSpeed[Index] = 0.0
		
		set_rendering(Index,kRenderFxNone,255,255,255,kRenderNormal,16)
		g_CuffItem[Index] = 0
		g_CuffKeep[Index] = 0
		H9_CuffIconHide(Index)

		ClassPut(Index,"cuff",0)
		
		if(id)
		{
			new Name[33],CufferName[33]
			h9_name_for(Index,id,CufferName,32)
			client_print(Index,print_chat,"[ARP] You have been uncuffed by %s.",CufferName)
			h9_name_for(id,Index,Name,32)
			client_print(id,print_chat,"[ARP] You have uncuffed %s.",Name)
			get_user_name(id,CufferName,32)
			get_user_name(Index,Name,32)
			
			// H9: the cuffs go back to whoever frees him when they were put on with an item (police take them)
			if(g_Cuffs && g_CuffItem[Index] && !h9_is_law(id))
				ARP_SetUserItemNum(id,g_Cuffs,ARP_GetUserItemNum(id,g_Cuffs) + 1)
			
			new Authid[36],CufferAuthid[36]
			get_user_authid(Index,Authid,35)
			get_user_authid(id,CufferAuthid,35)
			
			ARP_Log("Cuff: ^"%s<%d><%s><> uncuffed player ^"%s<%d><%s><>^"",CufferName,get_user_userid(id),CufferAuthid,Name,get_user_userid(Index),Authid)
		}
		
		ARP_ItemDone(Index)
		
		return PLUGIN_HANDLED
	}
	
	// H9: anyone who is not police cuffs with one Cuffs, which is used up; the re-cuffing of a player who spawns cuffed (id 0) uses none
	new Used
	if(id && g_Cuffs && !h9_is_law(id))
	{
		if(!ARP_GetUserItemNum(id,g_Cuffs))
		{
			client_print(id,print_chat,"[ARP] You do not have any cuffs in your inventory.")
			return PLUGIN_HANDLED
		}
		Used = 1
	}
	
	if(id)
		g_CuffKeep[Index] = 0

	if(!g_CuffKeep[Index] && !g_Adventure)
		for(new Count = 1;Count <= 35;Count++)
			client_cmd(Index,"weapon_%d;drop",Count)
	
	ClassPut(Index,"cuff",1)
	
	set_rendering(Index,kRenderFxGlowShell,255,0,0,kRenderNormal,16)
	
	g_MaxSpeed[Index] = entity_get_float(Index,EV_FL_maxspeed)
	
	H9_CuffIconShow(Index)
	
	if(id)
	{
		new Name[33],CufferName[33]
		h9_name_for(Index,id,CufferName,32)
		client_print(Index,print_chat,"[ARP] You have been cuffed by %s.",CufferName)
		h9_name_for(id,Index,Name,32)
		client_print(id,print_chat,"[ARP] You have cuffed %s.",Name)
		get_user_name(id,CufferName,32)
		get_user_name(Index,Name,32)
		
		if(Used)
		{
			ARP_SetUserItemNum(id,g_Cuffs,ARP_GetUserItemNum(id,g_Cuffs) - 1)
			g_CuffItem[Index] = 1
		}
		else
			g_CuffItem[Index] = 0
		
		new Authid[36],CufferAuthid[36]
		get_user_authid(Index,Authid,35)
		get_user_authid(id,CufferAuthid,35)
		
		ARP_Log("Cuff: ^"%s<%d><%s><> cuffed player ^"%s<%d><%s><>^"",CufferName,get_user_userid(id),CufferAuthid,Name,get_user_userid(Index),Authid)
	}
	
	ARP_ItemSet(Index)
	
	return PLUGIN_HANDLED
}

public EventHudRender(Name[],Data[],Len)
{	
	new id = Data[0]
	if(!is_user_alive(id) || Data[1] != HUD_PRIM)
		return
	
	new Mode = get_pcvar_num(p_Mode)
	if(g_Class[id] && (Mode == 1 && Proximity(id)) || (Mode == 2 && IsJailed(id)))
		ARP_AddHudItem(id,HUD_PRIM,0,"Jailed: No Salary")
	
	if(g_MaxSpeed[id])
		ARP_AddHudItem(id,HUD_PRIM,0,"Cuffed")
}

public ARP_Salary(id)
{
	new Mode = get_pcvar_num(p_Mode)
	if(g_Class[id] && (Mode == 1 && Proximity(id)) || (Mode == 2 && IsJailed(id)) || g_MaxSpeed[id])
		return PLUGIN_HANDLED
		
	return PLUGIN_CONTINUE
}

public client_PreThink(id)
	if(g_MaxSpeed[id] && is_user_alive(id))
	{
		entity_set_float(id,EV_FL_maxspeed,g_MaxSpeed[id] / 2)
		
		// thanks to harbu for this part, although it's pretty easy to replicate
		new bufferstop = entity_get_int(id,EV_INT_button)

		if(bufferstop != 0)
			entity_set_int(id,EV_INT_button,bufferstop & ~IN_ATTACK & ~IN_ATTACK2 & ~IN_ALT1 & ~IN_USE)

		if((bufferstop & IN_JUMP) && (entity_get_int(id,EV_INT_flags) & ~FL_ONGROUND & ~FL_DUCKING))
			entity_set_int(id,EV_INT_button,entity_get_int(id,EV_INT_button) & ~IN_JUMP)
		
		static Temp
		if(!g_CuffKeep[id] && !g_Adventure && ts_getuserwpn(id,Temp,Temp,Temp,Temp) != TSW_KUNG_FU)
			engclient_cmd(id,"drop")
	}
	
public ARP_Init()
{	
	ARP_RegisterPlugin("Jail Mod",ARP_VERSION,"The Apollo RP Team","Allows cops to jail players and provides cuffing")
	
	register_clcmd("jailmodmenu","CmdJailMod")
	register_clcmd("jail","JailCommand")
	
	p_Reconnect = register_cvar("arp_jail_reconnect","1")
	p_Death = register_cvar("arp_jail_death","1")
	p_Mode = register_cvar("arp_jail_mode","1")
	p_Distance = register_cvar("arp_jail_distance","90.0")
	
	for(new Count;Count < 10;Count++)
		g_Keys += (1<<Count)
	
	new File = ARP_FileOpen("jailmod.ini","r")
	// H9: a map without a jail file of its own has no jails; cuffing and the menu work all the same
	if(!File)
	{
		log_amx("[ARP] Jail Mod: no jailmod.ini for this map, so it has no jails.")
		register_menucmd(register_menuid(g_Menu),g_Keys,"MenuHandle")
		return PLUGIN_CONTINUE
	}
		
	new Buffer[128],Left[33],Right[33],Origins[3][11]
	while(!feof(File) && g_JailNum < MAX_JAILS)
	{
		fgets(File,Buffer,127)		
		if(Buffer[0] == ';')
			continue
			
		if(containi(Buffer,"[") != -1 && containi(Buffer,"]") != -1)
		{
			replace(Buffer,127,"[","")
			replace(Buffer,127,"]","")
			
			remove_quotes(Buffer)
			trim(Buffer)
			
			copy(g_JailNames[++g_JailNum],32,Buffer)
		}
		else if(containi(Buffer,"origin") != -1)
		{
			parse(Buffer,Left,32,Right,32)
			remove_quotes(Right)
			trim(Right)
			
			parse(Right,Origins[0],10,Origins[1],10,Origins[2],10)
			for(new Count;Count < 3;Count++)
				g_JailOrigins[g_JailNum][Count] = str_to_float(Origins[Count])
		}
		else if(containi(Buffer,"command") != -1)
		{
			parse(Buffer,Left,32,Right,32)
			remove_quotes(Right)
			trim(Right)
			
			copy(g_JailCommands[g_JailNum],32,Right)
		}
		// H9: the map's own controls of the cell
		else if(equali(Buffer,"cage",4) || equali(Buffer,"toggle",6) || equali(Buffer,"panel",5) || equali(Buffer,"door",4))
		{
			parse(Buffer,Left,32,Right,32)
			remove_quotes(Right)
			trim(Right)
			
			if(equali(Left,"cage"))
				copy(g_JailCage[g_JailNum],32,Right)
			else if(equali(Left,"toggle"))
				copy(g_JailToggle[g_JailNum],32,Right)
			else if(equali(Left,"panel"))
				copy(g_JailPanel[g_JailNum],32,Right)
			else if(equali(Left,"door"))
				copy(g_JailDoor[g_JailNum],32,Right)
		}
	}	
	
	fclose(File)
	
	register_menucmd(register_menuid(g_Menu),g_Keys,"MenuHandle")
	
	H9_JailPanels()
	
	return PLUGIN_CONTINUE
}

// H9: the jails' panels and glass doors are the doors of one property of the map, g_JailProperty:
// locked, and open to police (arp_police_access) alone. Made the first time a map's jail file names
// them, and kept in the map's own tables from then on.
H9_JailPanels()
{
	new Any
	for(new Count = 1;Count <= g_JailNum;Count++)
		if(g_JailPanel[Count][0] || g_JailDoor[Count][0])
			Any = 1
	if(!Any)
		return
	
	if(!ARP_ValidPropertyName(g_JailProperty))
	{
		new Access[JOB_ACCESSES + 1]
		get_cvar_string(g_PoliceAccessCvar,Access,JOB_ACCESSES)
		ARP_AddProperty(g_JailProperty,"Jail","","",0,1,ARP_AccessToInt(Access),0)
	}
	
	for(new Count = 1;Count <= g_JailNum;Count++)
	{
		if(g_JailPanel[Count][0] && !ARP_ValidDoorName(g_JailPanel[Count]))
			ARP_AddDoor(g_JailPanel[Count],0,g_JailProperty)
		if(g_JailDoor[Count][0] && !ARP_ValidDoorName(g_JailDoor[Count]))
			ARP_AddDoor(g_JailDoor[Count],0,g_JailProperty)
	}
}

#define H9_DOOR_NONE    -2
#define H9_DOOR_MOVING  -1

// H9: how the map's door Name stands: 0 shut, at rest where the map has it (its origin 0 0 0); 1 open,
// moved off it; H9_DOOR_MOVING; or H9_DOOR_NONE without a name or such a door
H9_DoorState(const Name[])
{
	new Ent = Name[0] ? find_ent_by_tname(0,Name) : 0
	if(Ent <= 0)
		return H9_DOOR_NONE
	
	new Float:Origin[3],Float:Velocity[3]
	entity_get_vector(Ent,EV_VEC_velocity,Velocity)
	if(vector_length(Velocity) > 0.0)
		return H9_DOOR_MOVING
	
	entity_get_vector(Ent,EV_VEC_origin,Origin)
	return vector_length(Origin) > 1.0 ? 1 : 0
}

// H9: every door of the map with this name, used once
H9_UseDoors(const Name[],By)
{
	new Ent
	while((Ent = find_ent_by_tname(Ent,Name)) > 0)
		force_use(By,Ent)
}

// H9: jail Num shut (Shut 1) or opened (0), its cage and the glass door in it, when the jail has a
// cage and what opens and shuts it and the cage is not moving. What opens and shuts it moves both at
// once, so it is fired only when both have to move; a glass door that police opened or shut by itself
// is not turned the wrong way. By is the player it is done for.
H9_SetCage(Num,Shut,By)
{
	if(Num < 1 || Num > g_JailNum || !g_JailCage[Num][0] || !g_JailToggle[Num][0])
		return
	
	new Cage = H9_DoorState(g_JailCage[Num]),Door = H9_DoorState(g_JailDoor[Num]),Toggle = find_ent_by_tname(0,g_JailToggle[Num])
	if(Cage < 0 || Toggle <= 0)
		return
	
	if(Cage == Shut && (Door == Shut || Door == H9_DOOR_NONE))
	{
		force_use(By,Toggle)
		return
	}
	
	if(Cage == Shut)
		H9_UseDoors(g_JailCage[Num],By)
	if(Door == Shut)
		H9_UseDoors(g_JailDoor[Num],By)
}

// H9: a cell's panel moves the cage and its glass door at once. While the glass door does not stand as
// the cage does, the panel opens or shuts the cage and leaves the glass door where it already is, so
// that a raised cage never leaves a shut glass door standing.
public EventPropertyUse(Name[],Data[],Len)
{
	new Ent = Data[1],Target[33]
	if(!is_valid_ent(Ent))
		return PLUGIN_CONTINUE
	
	entity_get_string(Ent,EV_SZ_targetname,Target,32)
	if(!Target[0])
		return PLUGIN_CONTINUE
	
	for(new Count = 1;Count <= g_JailNum;Count++)
	{
		if(!g_JailDoor[Count][0] || !equali(g_JailPanel[Count],Target))
			continue
		
		new Cage = H9_DoorState(g_JailCage[Count]),Door = H9_DoorState(g_JailDoor[Count])
		if(Cage == H9_DOOR_NONE || Door == H9_DOOR_NONE || (Cage == Door && Cage >= 0))
			return PLUGIN_CONTINUE
		
		if(Cage >= 0)
			H9_SetCage(Count,Cage,Data[0])
		
		return PLUGIN_HANDLED
	}
	
	return PLUGIN_CONTINUE
}

public EventDeathMsg()
{	
	// H9: the symbol goes with the cuffs, whatever the jail mode
	new Dead = read_data(2)
	if(Dead >= 1 && Dead <= MAX_PLAYERS)
	{
		H9_CuffIconHide(Dead)
		g_CuffItem[Dead] = 0
		g_CuffKeep[Dead] = 0
	}
	
	ON_CHECK()
	
	new id = read_data(2)
	if(!is_user_connected(id))
		return
	
	g_Died[id] = 0
	g_MaxSpeed[id] = 0.0
	
	ClassPut(id,"cuff",0)

	// H9: on a map without jails nobody gets out of one
	if(!g_JailNum)
		return

	if(get_pcvar_num(p_Death))
		ClassPut(id,"jail",0)
	
	if(get_pcvar_num(p_Mode) == 1)
		ClassPut(id,"jail",Proximity(id))
}

public JailCommand(id)
{
	if(!h9_is_law(id) || !get_pcvar_num(p_Mode))
		return PLUGIN_HANDLED
		
	new Arg[33],Num,List[MAX_JAILS],Index,Body
	read_argv(1,Arg,32)
	
	get_user_aiming(id,Index,Body,200)
	if(!Index || !is_user_alive(Index))
		return PLUGIN_HANDLED
	
	for(new Count = 1;Count <= g_JailNum;Count++)
	{
		if(equali(Arg,g_JailCommands[Count]))
		{
			// H9: jails are numbered from 1, as the menu has them
			for(new Count2 = 1;Count2 <= g_JailNum;Count2++)
				if(equali(g_JailCommands[Count],g_JailCommands[Count2]))
					List[Num++] = Count2
			
			Count = List[random_num(0,Num - 1)]
			
			PutInJail(id,Index,Count)
			
			break
		}
	}
	
	return PLUGIN_HANDLED
}

public client_disconnect(id)
{	
	H9_CuffIconHide(id)
	g_CuffItem[id] = 0
	g_MenuPage[id] = 0
	g_Died[id] = 0
	g_MaxSpeed[id] = 0.0
	
	// H9: a player whose class never loaded has none to save
	if(g_Class[id])
	{
		if(g_CuffKeep[id])
			ARP_ClassSetInt(g_Class[id],"cuff",0)
		
		// H9: whoever joins again before his old connection has ended is here twice, with one class for both: it stays open for the other one
		new Close = 1
		for(new i = 1;i <= MAX_PLAYERS;i++)
			if(i != id && g_Class[i] == g_Class[id])
				Close = 0
		ARP_ClassSave(g_Class[id],Close)
	}
	g_CuffKeep[id] = 0
	g_Class[id] = Class:0
}

public SaveHandle(Class:ClassId,Name[],Data[])
{
	if(g_PluginEnd)
		return
	
	new id = str_to_num(Data)
	if(is_user_alive(id) && g_JailNum && get_pcvar_num(p_Mode) == 1)
	{
		new Prox = Proximity(id)
		//Prox ? ARP_ClassSetInt(ClassId,"jail",Prox) : ARP_ClassDeleteKey(ClassId,"jail")
		ARP_ClassSetInt(ClassId,"jail",Prox)
	}
}

public EventResetHUD(id)
{	
	if(!g_Class[id] || !is_user_alive(id) || !is_user_connected(id))
		return
	
	new Jail = IsJailed(id),Cuffed = IsCuffed(id)
	if(Jail)
	{
		// get back in jail
		entity_set_origin(id,g_JailOrigins[Jail])
		H9_SetCage(Jail,1,id)
		
		client_print(id,print_chat,"[ARP] You are in jail.")
	}
	if(Cuffed)
	{
		new Data[3]
		Data[0] = id
		Data[2] = 1
		EventCuffed("",Data,3)
	}
}

public CmdJailMod(id)
{
	if(!h9_is_law(id))
		return client_print(id,print_chat,"[ARP] You don't have access to this command.")
	
	ON_CHECK(PLUGIN_CONTINUE)
		
	static Menu[512]
	new Pos,Num,Keys = (1<<7|1<<8|1<<9),Mode = get_pcvar_num(p_Mode)
	
	Pos += format(Menu[Pos],sizeof Menu - Pos - 1,"Jail Mod^n^n")
	for(new Count = g_MenuPage[id] * ITEMS_PER_MENU + 1;Count <= g_MenuPage[id] * ITEMS_PER_MENU + ITEMS_PER_MENU;Count++)
		if(g_JailNames[Count][0] && Count <= g_JailNum)
		{
			Keys |= (1<<Num)
			Pos += format(Menu[Pos],sizeof Menu - Pos - 1,"%d. %s^n",++Num,g_JailNames[Count])
		}
		
	if(Mode == 2)
		Keys |= (1<<6)
		
	Pos += format(Menu[Pos],sizeof Menu - Pos - 1,"%s^n^n8. Last Page^n9. Next Page^n^n0. Exit",Mode == 2 ? "^n7. Free Target Player" : "")
	
	arpvgui_show_menu(id,Keys,Menu,-1,g_Menu,"arpjail.menu")
	
	return PLUGIN_HANDLED
}
	
public MenuHandle(id,Key)
	switch(Key)
	{
		case 6 :
		{
			new Index,Body
			get_user_aiming(id,Index,Body,500)
			
			if(!Index || !is_user_alive(Index))
				return
			
			FreePlayer(id,Index)
		}
		case 7 :
		{
			if(g_MenuPage[id])
				g_MenuPage[id]--
			
			CmdJailMod(id)
		}
		case 8 :
		{
			if((g_MenuPage[id] + 1) * ITEMS_PER_MENU + ITEMS_PER_MENU < g_JailNum)
				g_MenuPage[id]++
			
			CmdJailMod(id)
		}
		case 9 :
			return
		default :
		{
			new RealKey = g_MenuPage[id] * ITEMS_PER_MENU + Key + 1
			
			if(RealKey > MAX_JAILS)
			{
				CmdJailMod(id)
				return 
			}
			
			new Index,Body
			get_user_aiming(id,Index,Body,500)
			
			if(!Index || !is_user_alive(Index))
				return
			
			PutInJail(id,Index,RealKey)
		}
	}

PutInJail(id,Index,Num)
{
	new Data[3]
	Data[0] = id
	Data[1] = Index
	if(ARP_CallEvent("Player_Jail",Data,2))
		return
	
	entity_set_origin(Index,g_JailOrigins[Num])
	// H9: and its cage shut on him
	H9_SetCage(Num,1,id)

	new Name[33],JailerName[33]
	h9_name_for(id,Index,Name,32)
	client_print(id,print_chat,"[ARP] You have sent %s to %s.",Name,g_JailNames[Num])
	h9_name_for(Index,id,JailerName,32)
	client_print(Index,print_chat,"[ARP] You have been sent to %s by %s.",g_JailNames[Num],JailerName)
	get_user_name(Index,Name,32)
	get_user_name(id,JailerName,32)
	
	new Authid[36],JailerAuthid[36]
	get_user_authid(id,Authid,35)
	get_user_authid(Index,JailerAuthid,35)
		
	ARP_Log("Jail: ^"%s<%d><%s><> jailed player ^"%s<%d><%s><>^"",JailerName,get_user_userid(id),JailerAuthid,Name,get_user_userid(Index),Authid)
	
	ClassPut(Index,"jail",Num)
}
			
FreePlayer(id,Index)
{
	new Jail = IsJailed(Index)
	if(!Jail || !get_pcvar_num(p_Reconnect))
		return PLUGIN_CONTINUE
	
	new Name[33],JailerName[33]
	h9_name_for(id,Index,Name,32)
	client_print(id,print_chat,"[ARP] You have freed %s from jail.",Name)
	h9_name_for(Index,id,JailerName,32)
	client_print(Index,print_chat,"[ARP] You have been freed from jail by %s.",JailerName)
	get_user_name(Index,Name,32)
	get_user_name(id,JailerName,32)
	
	new Authid[36],JailerAuthid[36]
	get_user_authid(id,Authid,35)
	get_user_authid(Index,JailerAuthid,35)
		
	ARP_Log("Jail: ^"%s<%d><%s><> freed player ^"%s<%d><%s><>^"",JailerName,get_user_userid(id),JailerAuthid,Name,get_user_userid(Index),Authid)
	
	ClassPut(Index,"jail",0)
	// H9: and his cage opened
	H9_SetCage(Jail,0,id)
	
	return PLUGIN_HANDLED
}

Proximity(id)
{	
	new Float:Origin[3]
	entity_get_vector(id,EV_VEC_origin,Origin)
	
	for(new Count = 1;Count <= g_JailNum;Count++)
		if(vector_distance(Origin,g_JailOrigins[Count]) < get_pcvar_float(p_Distance))
			return Count
		
	return 0
}
