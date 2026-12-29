#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_Jobs>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Uniform>
#include <ApolloRP_H9Cover>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_H9Vacuum>

// H9: ARP_Uniforms -- uniforms as items (docs\ARP_UNIFORMS.txt). A uniform is an ARP item a player puts on: using it opens a picker of the models of its list,
// grouped by base model, then a small menu of that base's variants (Clean, Dust, Soot, ...). The model he picks is put on him through ARP_ForceModel, which keeps it
// while he wears the uniform and gives him back the model he had when he takes it off.
//
// THE UNIFORMS are written in configs\arp\uniforms.ini, one section each (the file says how): the item's name and description, the faction that wears it, its models
// (a cvar such as arp_h9_models_msr, or a list), the variants' suffixes and labels, and "anyone 1" for a disguise that any faction may wear. Read once, when ARP
// registers its items (a map load); every uniform is an item of its own, registered with the handler _Uniform.
//
// THE RULE: a uniform is worn only while arp_h9_uniforms is 1 and ARP_ForceModel's rule holds (arp_h9_forcemodel 1, team play running:
// ARP_H9_UniformRule). Only the members of its faction (ARP_H9_UniformTeam: the team field; his character's faction on an adventure map) may wear it; a uniform marked "anyone" may be worn by
// a member of any faction while arp_h9_uniforms_disguise is 1, and with that switch 0 it is its faction's alone. One uniform at a time: putting on a second takes
// the first off.
//
// WHERE IT COMES FROM: a faction's recruiting office (ARP_NPCs) gives a member its plain uniform, free, while he has none with him (H9_UniformIssue). With
// arp_h9_uniforms_only 1 (ARP_ForceModel) the faction's models come with the uniform alone.
//
// TAKING IT OFF: from the item (using it again), arp_uniform_off or say /takeoff. It comes off by itself, and the model goes back, when he no longer has the item
// (a drop or a gift takes it off first, by the Item_Drop and Item_Give events; a trade, a sale or a search within a second, by the check of uni_tick), when his faction may no longer wear it, when
// arp_h9_uniforms or the force's rule is turned off. Death keeps it on.
//
// THE DISGUISE: while arp_h9_uniforms_hide is 1, a member of another faction who wears a uniform marked "anyone" passes for one of its faction: the look-at plaque, local
// talk, the use menu and trades call him by the uniform's cover name, without a job, and no faction mark is over his head (include\ApolloRP_H9Cover.inc). It ends when he
// hurts another player, when he is searched or when he dies. He keeps the clothes on, and putting the uniform on again hides him again.
//
// CUSTOM CLOTHING: a section of uniforms.ini with "custom 1" is clothes of the wearer's own choosing. Using it asks for the name of a model (a folder of models\player,
// typed in the chat line), and that model is put on through ARP_ForceModel as for any uniform. Anyone may wear it, whatever his faction, and it hides nobody: it is not a
// disguise. It is worn only while arp_h9_uniforms_custom is 1. A model that is not installed here, or that belongs to a faction (a name in arp_h9_models_msr, _ins or _pro, or
// in arp_h9_uniforms_custom_block), is refused: those are worn only by the faction's uniform. It comes off as any uniform does, and is kept with the character as one is.
//
// KEPT: the uniform he wears and its model are kept with his character: in the table arp_h9_uniforms under ARP's character key, written when ARP saves him
// (Player_Save) and read when ARP has loaded him (Player_Ready); and, with ARP_H9Central, in the central character's data (it calls H9Central_UniformGet and
// H9Central_UniformLoad below). A kept uniform is put on again once ARP_TS has placed him on his team and the rule holds; while the rule does not hold it stays
// kept, unworn.
//
// BY GENDER: a uniform's picker shows a woman its female models (a name with "fem" in it), a blond woman its "bfem" ones where it has them, and a man the others. A uniform
// whose list has no female model is given its faction's female models (arp_h9_models_msr, _ins or _pro) for her. Her gender is her character's (ARP_H9Central's "gender"),
// else her look: the model she had before any uniform.
//
// SPACE SUITS: a section with "space 1" is a space suit (docs\ARP_UNIFORMS.txt, 12). One with "soft 1" as well is a SOFTSUIT: cheaper (arp_h9_softsuit_price),
// its air store is arp_h9_softsuit_store percent of a Space Suit's and it uses air arp_h9_softsuit_use times as fast. It is one item; its model is picked for the wearer from his look (the model he had before
// any uniform) by the section's map line, else by his gender (male, female, blond). It needs arp_h9_spacesuit 1 and no faction, and the force keeps it whatever its rule
// (ARP_H9_UniformModelOn with always 1). On an AIRLESS map (include\ApolloRP_H9Vacuum.inc: a name that begins with arp_h9_vacuum_prefix, or one of
// configs\arp\space_maps.ini; or arp_h9_vacuum_force 1)
// a living player who wears none, and pilots no mech (ARP_H9Mech: inside it he needs no suit and uses no air), chokes: arp_h9_vacuum_damage every arp_h9_vacuum_every seconds, with gasps while arp_h9_vacuum_sounds is 1, until he dies. Bots do not choke.
// THE AIR: with arp_h9_oxygen 1 a worn suit uses its air on an airless map (a full suit lasts arp_h9_oxygen_minutes); with none left he chokes as if he wore none. The
// Oxygen Tank item fills it by arp_h9_oxygen_fill percent. The air is kept with the character (the table arp_h9_oxygen, and "oxygen" in the central character's data). The
// OXYGEN panel (HUDK_OXYGEN_HEAD and _BAR in the second HUD) shows it while a suit is worn, on any map, and on an airless map without one; arp_oxygen or
// say /oxygen hides it and shows it again. A tank fills the air anywhere.
// A HOOK for air inside: the forward ARP_H9_VacuumAir(id): a plugin that returns PLUGIN_HANDLED says he stands where there is air (a pressurised room): ARP_H9Air does, by configs\arp\maps\<map>\air.ini.
// LOW GRAVITY: on an airless map a living player (a bot as well) out of the air (the hook above) and in no mech falls and jumps with arp_h9_vacuum_gravity times the gravity
// (1, the plugin's default, is off; arp.cfg ships 0.5). In a pressurised room or a ship it is the normal gravity again. It is looked at with the air, once a second, and
// set every frame (the game puts 1 back on the ground each frame): before the movement, and after it so that his game predicts the same. A lower gravity of the
// game's own (the super jump, a hit that throws him) is kept.

#pragma dynamic 16384

#define UNI_MAX 12          // the uniforms the file may define
#define UNI_MODELS 96       // the models of one uniform's list
#define UNI_VARS 16         // the variants (suffixes) of one uniform
#define UNI_NAME 32         // a model's name
#define UNI_ITEM 33         // an item's name (ARP's limit is 32 characters)
#define UNI_LIST 2048       // a list of models, as text
#define UNI_VAR 24          // a suffix, a label
#define UNI_TASK 73711
#define UNI_GRACE 30.0      // seconds a kept uniform that cannot be put on again is waited for (his team, his items) before it is let go

new p_On
new p_Disguise
new p_Hide
new p_Custom
new p_CustomBlock
new p_Sounds                                     // arp_h9_uniform_sounds: a uniform is heard going on and coming off
new bool:g_SoundsOk                              // both sounds precached
new bool:g_DiedIn[MAX_PLAYERS + 1]               // the uniform went into his body as he died: it comes off unheard when he is back
new const g_SndOn[] = "h9/uniform_on.wav"
new const g_SndOff[] = "h9/uniform_off.wav"

new bool:g_HaveForce
new bool:g_Loaded

// the uniforms of uniforms.ini
new g_UNum
new g_UName[UNI_MAX][UNI_ITEM]
new g_UDesc[UNI_MAX][64]                         // ARP keeps 63 characters of a description
new g_UFaction[UNI_MAX]
new g_UAnyone[UNI_MAX]
new g_UCustom[UNI_MAX]                           // 1: clothes of his own choosing (a model typed in), no faction, no disguise
new g_UJob[UNI_MAX][33]                          // the one job that wears it (empty: every member of its faction)
new g_UCover[UNI_MAX][33]                        // the name a disguised wearer passes for
new bool:g_Cover[MAX_PLAYERS + 1]                // his disguise has not been seen through
new Float:g_Health                               // of who is being hurt, before the blow
new g_USrc[UNI_MAX][UNI_LIST]                    // the models line as written: a cvar's name, or a list
new g_UClean[UNI_MAX][UNI_VAR]
new g_UVarNum[UNI_MAX]
new g_UVarSuf[UNI_MAX][UNI_VARS][UNI_VAR]
new g_UVarLab[UNI_MAX][UNI_VARS][UNI_VAR]
new g_UItem[UNI_MAX]

// each uniform's models as last parsed: installed ones only, grouped by base
new g_UHash[UNI_MAX]
new g_UMCount[UNI_MAX]
new g_UModel[UNI_MAX][UNI_MODELS][UNI_NAME]
new g_UMBase[UNI_MAX][UNI_MODELS]                // the base a model belongs to
new g_UMVar[UNI_MAX][UNI_MODELS]                 // its variant: 0 the base itself (clean), k the k-th suffix
new g_UBCount[UNI_MAX]
new g_UBFirst[UNI_MAX][UNI_MODELS]               // a base's name is the first g_UBLen characters of its first model's
new g_UBLen[UNI_MAX][UNI_MODELS]

// the players
new g_Worn[MAX_PLAYERS + 1]                      // the uniform he wears, plus one (0: none)
new g_WornModel[MAX_PLAYERS + 1][UNI_NAME]
new g_PendName[MAX_PLAYERS + 1][UNI_ITEM]        // a kept uniform not yet put on again
new g_PendModel[MAX_PLAYERS + 1][UNI_NAME]
new Float:g_PendSince[MAX_PLAYERS + 1]
new bool:g_Placed[MAX_PLAYERS + 1]               // ARP_TS has placed him on a team since he joined
new g_PickU[MAX_PLAYERS + 1]                     // the picker he has open
new g_PickHash[MAX_PLAYERS + 1]
new g_Ask[MAX_PLAYERS + 1]                       // the custom clothing he was asked a model for, plus one (0: none)

// the table
new g_DbKey[MAX_PLAYERS + 1][36]
new g_DbSaved[MAX_PLAYERS + 1][UNI_ITEM + UNI_NAME + 2]
new g_DbSeq[MAX_PLAYERS + 1]
new g_DbMade
new Float:g_DbFailUntil
new const g_DbTable[] = "arp_h9_uniforms"

// space suits, the vacuum and the air
#define UNI_MAP 512         // a space suit's map line
new g_USpace[UNI_MAX]                            // 1: a space suit
new g_USoft[UNI_MAX]                             // 1: a softsuit: a space suit with a smaller store that uses its air faster
new g_UMap[UNI_MAX][UNI_MAP]                     // "look=suit;look=suit": the longest look that his model's name holds picks the suit
new g_UMale[UNI_MAX][UNI_NAME]                   // the suit of a man whose look the map line does not know
new g_UFemale[UNI_MAX][UNI_NAME]                 // of a woman
new g_UBlond[UNI_MAX][UNI_NAME]                  // of a blond woman; none: the female one
new g_Gender[MAX_PLAYERS + 1] = {-1,...}         // his character's gender by ARP_H9Central: -1 not known, 0 male, 1 female
new p_Space
new p_VacDamage
new p_VacEvery
new p_VacSounds
new p_VacPrefix
new p_VacForce
new p_Oxygen
new p_OxyMinutes
new p_OxyFill
new p_VacGravity                                 // arp_h9_vacuum_gravity
new bool:g_LowG[MAX_PLAYERS + 1]                 // out of the air on an airless map: the low gravity
new bool:g_InAir[MAX_PLAYERS + 1]                // on an airless map, where there is air (a pressurised room, a ship): the OXYGEN panel says so
new Float:g_LowGrav = 1.0                        // its value, rounded as the game sends it (1/32)
new bool:g_GravHooked                            // the think forwards are registered (on an airless map alone)
new g_Tank                                       // the Oxygen Tank item
new g_Spaced = -1                                // the first space suit of uniforms.ini that is no softsuit, -1: none
new g_Softed = -1                                // the first softsuit, -1: none
new p_SoftStore
new p_SoftUse
new g_MapName[64]
new Float:g_VacNext[MAX_PLAYERS + 1]
new bool:g_VacSaid[MAX_PLAYERS + 1]
new g_VacEnt
new g_VacFwd
new bool:g_VacSnd
new bool:g_Gasping[MAX_PLAYERS + 1]             // his gasp plays: breathe2.wav is a looping sound, so it is stopped when the choking ends
new const g_SndGasp[] = "player/breathe2.wav"
new const g_SndPain[][] = {"player/pain1.wav","player/pain2.wav","player/pain3.wav"}
new const g_SndTank[] = "ambience/steamburst1.wav"   // an oxygen tank fills his suit
new bool:g_TankSnd
new Float:g_Air[MAX_PLAYERS + 1]                 // his suit's air in percent of a Space Suit's full store, 0 to 100 (a softsuit holds only a part of it)
new g_AirSaved[MAX_PLAYERS + 1]                  // in tenths, as last written; -1: nothing read yet
new g_AirSeq[MAX_PLAYERS + 1]
new bool:g_AirOff[MAX_PLAYERS + 1]               // he hid the OXYGEN panel (arp_oxygen)
new g_AirLow[MAX_PLAYERS + 1]                    // how far he was told his air is low: 0 not, 1 once, 2 a softsuit's last warning
new const g_AirTable[] = "arp_h9_oxygen"

forward bool:uni_airless()
forward bool:uni_space_pick(id,u,out[],len)
forward bool:uni_space_for(u,const look[],sex,out[],len)
forward bool:uni_shows(u,m,sex)
forward bool:vac_suited(id)
forward air_suit(id)
forward Float:air_hold(u)
forward Float:air_rate(u)
forward Float:air_shown(id)
forward air_left(id,out[],len)
forward bool:vac_mech(id)
forward bool:vac_air(id)

forward bool:uni_allowed(u,team)
forward bool:uni_can_use(id,u,bool:say)
forward bool:uni_rule()
forward bool:uni_hidden(id)
forward bool:uni_db_ready()
forward bool:uni_custom_ok(const model[],why[],len)
forward bool:uni_in_list(const list[],const model[])

// ---------------------------------------------------------------------------------------------------------------------- the plugin

public plugin_natives()
	set_native_filter("uni_native_filter")

// ARP_ForceModel's natives: without it the plugin loads and no uniform can be worn
public uni_native_filter(const name[],index,trap)
{
	#pragma unused index

	if(!trap && equal(name,"ARP_H9_Uniform",14))
		return PLUGIN_HANDLED

	return PLUGIN_CONTINUE
}

public plugin_precache()
{
	arpvgui_precache()
	if(h9_cfg_num("arp_h9_spacesuit",0) && h9_cfg_num("arp_h9_vacuum_sounds",0))
	{
		new snd[64],bool:all = true
		formatex(snd,charsmax(snd),"sound/%s",g_SndGasp)
		all = file_exists(snd,true) ? true : false
		if(all)
		{
			precache_sound(g_SndGasp)
			for(new i;i < sizeof(g_SndPain);i++)
				precache_sound(g_SndPain[i])
			g_VacSnd = true
		}
		else
			log_amx("[ARP] uniforms: %s is not there: the vacuum is not heard.",snd)
	}
	new path[64]
	formatex(path,charsmax(path),"sound/%s",g_SndTank)
	if(h9_cfg_num("arp_h9_spacesuit",0) && file_exists(path,true))
	{
		precache_sound(g_SndTank)
		g_TankSnd = true
	}
	formatex(path,charsmax(path),"sound/%s",g_SndOff)
	if(h9_cfg_num("arp_h9_uniform_sounds",0) && file_exists(path))
	{
		formatex(path,charsmax(path),"sound/%s",g_SndOn)
		if(file_exists(path))
		{
			precache_sound(g_SndOn)
			precache_sound(g_SndOff)
			g_SoundsOk = true
		}
	}
}

// a uniform going on (on) or coming off, heard by him and those near him
uni_sound(id,bool:on)
{
	if(!g_SoundsOk || !p_Sounds || !get_pcvar_num(p_Sounds) || !is_user_alive(id))
		return
	emit_sound(id,CHAN_ITEM,on ? g_SndOn : g_SndOff,0.8,ATTN_NORM,0,PITCH_NORM)
}

public ARP_Init()
{
	ARP_RegisterPlugin("Uniforms",ARP_VERSION,"H9","Uniform items that put a faction's model on")

	p_On = register_cvar("arp_h9_uniforms","0")
	p_Disguise = register_cvar("arp_h9_uniforms_disguise","0")
	p_Hide = register_cvar("arp_h9_uniforms_hide","1")
	p_Custom = register_cvar("arp_h9_uniforms_custom","0")
	// arp_h9_uniform_sounds 1: a uniform is heard going on and coming off (sound/h9/uniform_on.wav, uniform_off.wav; read at map load for the precache)
	p_Sounds = register_cvar("arp_h9_uniform_sounds","0")
	p_CustomBlock = register_cvar("arp_h9_uniforms_custom_block","")
	p_Space = register_cvar("arp_h9_spacesuit","0")
	register_cvar("arp_h9_spacesuit_price","25000")
	// the Dock Master's price of a softsuit, the cheaper space suit with the smaller air store
	register_cvar("arp_h9_softsuit_price","10000")
	// the size of a softsuit's air store as a percent of the Space Suit's (1 to 100)
	p_SoftStore = register_cvar("arp_h9_softsuit_store","50")
	// how fast a softsuit uses its air against the Space Suit (0.1 to 10; 2 is twice as fast)
	p_SoftUse = register_cvar("arp_h9_softsuit_use","2.0")
	p_VacDamage = register_cvar("arp_h9_vacuum_damage","5")
	p_VacEvery = register_cvar("arp_h9_vacuum_every","2")
	p_VacSounds = register_cvar("arp_h9_vacuum_sounds","0")
	p_VacPrefix = register_cvar("arp_h9_vacuum_prefix","adv_space_")
	p_VacForce = register_cvar("arp_h9_vacuum_force","0")
	p_Oxygen = register_cvar("arp_h9_oxygen","0")
	p_OxyMinutes = register_cvar("arp_h9_oxygen_minutes","30")
	p_OxyFill = register_cvar("arp_h9_oxygen_fill","100")
	register_cvar("arp_h9_oxygen_tank_price","2500")
	// out of the air on an airless map: this times the gravity, for every living player (0.05 to 1; 1 is off)
	p_VacGravity = register_cvar("arp_h9_vacuum_gravity","1")

	ARP_RegisterEvent("Player_Ready","EventReady")
	ARP_RegisterEvent("Player_Save","EventSave")
	ARP_RegisterEvent("HUD_Render","EventHud")
	ARP_RegisterEvent("Item_Description","EventDescription")
	ARP_RegisterEvent("Item_Drop","EventDrop")
	ARP_RegisterEvent("Item_Give","EventGive")
	ARP_RegisterEvent("Player_Search","EventSearch")
}

public plugin_init()
{
	arpvgui_init("arpuni")

	g_HaveForce = LibraryExists("arp_forcemodel",LibType_Library) ? true : false
	if(!g_HaveForce)
		log_amx("[ARP] uniforms: ARP_ForceModel is not loaded: no uniform can be worn.")

	ARP_RegisterCmd("arp_uniform","CmdUniform","- the menu of the uniform you wear: take it off or pick another model")
	ARP_RegisterCmd("arp_uniform_off","CmdUniformOff","- takes off the uniform you wear")
	ARP_RegisterChat("/uniform","CmdUniform","- the menu of the uniform you wear")
	ARP_RegisterChat("/takeoff","CmdUniformOff","- takes off the uniform you wear")
	register_srvcmd("arp_h9_uniforms_list","CmdList")
	register_srvcmd("arp_h9_uniform_of","CmdUniformOf")
	register_clcmd("arp_h9_clothes","CmdClothes")
	ARP_RegisterCmd("arp_oxygen","CmdOxygen","- your space suit's air; hides the OXYGEN panel or shows it again")
	ARP_RegisterChat("/oxygen","CmdOxygen","- your space suit's air; hides the OXYGEN panel or shows it again")
	register_srvcmd("arp_h9_vacuum_status","CmdVacuum")
	register_srvcmd("arp_h9_spacesuit_for","CmdSuitFor")
	g_VacFwd = CreateMultiForward("ARP_H9_VacuumAir",ET_STOP,FP_CELL)
	get_mapname(g_MapName,charsmax(g_MapName))
	RegisterHam(Ham_TakeDamage,"player","HurtBefore")
	RegisterHam(Ham_TakeDamage,"player","HurtAfter",1)
	register_event("DeathMsg","EventDeath","a")

	set_task(1.0,"uni_tick",UNI_TASK,_,_,"b")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(UNI_TASK)
	pause("d")
}

public ARP_RegisterItems()
{
	uni_load()

	for(new u;u < g_UNum;u++)
	{
		g_UItem[u] = ARP_RegisterItem(g_UName[u],"_Uniform",g_UDesc[u],0)
		if(!g_UItem[u])
			log_amx("[ARP] uniforms: the item ^"%s^" could not be registered.",g_UName[u])
		else if(g_USpace[u] && g_USoft[u] && g_Softed < 0)
			g_Softed = u
		else if(g_USpace[u] && !g_USoft[u] && g_Spaced < 0)
			g_Spaced = u
	}

	g_Tank = ARP_RegisterItem("Oxygen Tank","_OxygenTank","Air for a space suit. Use it to fill your suit.",0)
}

public client_putinserver(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_Worn[id] = 0
	g_Cover[id] = false
	g_WornModel[id][0] = 0
	g_PendName[id][0] = 0
	g_PendModel[id][0] = 0
	g_Placed[id] = false
	g_Ask[id] = 0
	g_DbKey[id][0] = 0
	g_DbSaved[id][0] = 0
	g_DbSeq[id]++
	g_Gender[id] = -1
	g_Air[id] = 100.0
	g_AirSaved[id] = -1
	g_AirSeq[id]++
	g_AirOff[id] = false
	g_AirLow[id] = 0
	g_VacSaid[id] = false
	g_VacNext[id] = 0.0
	g_LowG[id] = false
	g_InAir[id] = false
	g_Gasping[id] = false
}

// nothing is forgotten here: ARP saves a leaving player after this may have run, and the save must still find what he wore. client_putinserver starts afresh.
public client_disconnected(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Placed[id] = false
}

// ARP_TS has placed him on a team: a kept uniform may be put on again, and a worn one comes off when his new faction may not wear it
public ARP_H9_TeamChanged(id,oldteam,newteam)
{
	#pragma unused oldteam

	if(id < 1 || id > MAX_PLAYERS)
		return

	g_Placed[id] = true

	if(g_Worn[id] && !uni_allowed(g_Worn[id] - 1,newteam))
	{
		new u = g_Worn[id] - 1,team[40]
		ARP_H9_TeamName(newteam,team,39)
		uni_off(id)
		client_print(id,print_chat,"[ARP] You are on the %s now: you take off the %s.",team[0] ? team : "no team",g_UName[u])
	}
}

// he is about to drop or give the uniform he wears and keeps none of it: it comes off first. Other ways out (a trade, a sale, a search) are seen by uni_tick: the
// core's count hook ARP_InvOnCount cannot be used for them, because ARP_Inventory's answer for a count of none (1) ends that forward before this plugin.
public EventDrop(Name[],Data[],Len)
{
	#pragma unused Name,Len

	uni_leaving(Data[0],Data[1],Data[2])

	return PLUGIN_CONTINUE
}

public EventGive(Name[],Data[],Len)
{
	#pragma unused Name,Len

	uni_leaving(Data[0],Data[2],Data[3])

	return PLUGIN_CONTINUE
}

uni_leaving(id,itemid,num)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Worn[id])
		return

	new u = g_Worn[id] - 1
	if(g_UItem[u] != itemid || ARP_GetUserItemNum(id,itemid) > num)
		return
	// the uniform that went into his body as he died: his body keeps the look he died in, and it comes off when he is back (the tick)
	if(!is_user_alive(id))
	{
		g_DiedIn[id] = true
		return
	}

	uni_off(id)
	client_print(id,print_chat,"[ARP] You take off the %s.",g_UName[u])
}

// ---------------------------------------------------------------------------------------------------------------------- uniforms.ini

uni_load()
{
	if(g_Loaded)
		return

	g_Loaded = true

	new path[160]
	get_configsdir(path,159)
	add(path,159,"/arp/uniforms.ini")

	new f = fopen(path,"rt")
	if(!f)
	{
		log_amx("[ARP] uniforms: %s is not there: no uniform is registered.",path)
		return
	}

	static line[UNI_LIST + 160],value[UNI_LIST + 160]
	new key[32],u = -1,pos

	while(!feof(f))
	{
		line[0] = 0
		fgets(f,line,charsmax(line))
		trim(line)

		if(!line[0] || line[0] == ';' || line[0] == '#' || (line[0] == '/' && line[1] == '/'))
			continue

		if(line[0] == '[')
		{
			uni_close(u)
			u = -1

			pos = contain(line,"]")
			if(pos < 2)
			{
				log_amx("[ARP] uniforms: a section with no name (%s) is skipped.",line)
				continue
			}

			if(g_UNum >= UNI_MAX)
			{
				log_amx("[ARP] uniforms: more than %d uniforms: %s and the ones after it are skipped.",UNI_MAX,line)
				continue
			}

			u = g_UNum++
			line[pos] = 0
			copy(g_UName[u],UNI_ITEM - 1,line[1])
			trim(g_UName[u])
			g_UDesc[u][0] = 0
			g_UFaction[u] = 0
			g_UAnyone[u] = 0
			g_UCustom[u] = 0
			g_USpace[u] = 0
			g_USoft[u] = 0
			g_UMap[u][0] = 0
			g_UMale[u][0] = 0
			g_UFemale[u][0] = 0
			g_UBlond[u][0] = 0
			g_UJob[u][0] = 0
			g_USrc[u][0] = 0
			copy(g_UClean[u],UNI_VAR - 1,"Clean")
			g_UVarNum[u] = 0
			g_UHash[u] = 0
			g_UMCount[u] = 0
			g_UBCount[u] = 0

			continue
		}

		if(u < 0)
			continue

		pos = contain(line,"=")
		if(pos < 1)
		{
			log_amx("[ARP] uniforms: [%s]: a line that is no key = value is skipped (%s).",g_UName[u],line)
			continue
		}

		copy(key,min(pos,31),line)
		trim(key)
		copy(value,charsmax(value),line[pos + 1])
		trim(value)

		if(equali(key,"description"))
			copy(g_UDesc[u],63,value)
		else if(equali(key,"faction"))
			g_UFaction[u] = uni_faction(value)
		else if(equali(key,"anyone"))
			g_UAnyone[u] = str_to_num(value) ? 1 : 0
		else if(equali(key,"custom"))
			g_UCustom[u] = str_to_num(value) ? 1 : 0
		else if(equali(key,"space"))
			g_USpace[u] = str_to_num(value) ? 1 : 0
		else if(equali(key,"soft"))
			g_USoft[u] = str_to_num(value) ? 1 : 0
		else if(equali(key,"map"))
			copy(g_UMap[u],UNI_MAP - 1,value)
		else if(equali(key,"male"))
			copy(g_UMale[u],UNI_NAME - 1,value)
		else if(equali(key,"female"))
			copy(g_UFemale[u],UNI_NAME - 1,value)
		else if(equali(key,"blond"))
			copy(g_UBlond[u],UNI_NAME - 1,value)
		else if(equali(key,"job"))
			copy(g_UJob[u],32,value)
		else if(equali(key,"cover"))
			copy(g_UCover[u],32,value)
		else if(equali(key,"models"))
			copy(g_USrc[u],UNI_LIST - 1,value)
		else if(equali(key,"clean"))
			copy(g_UClean[u],UNI_VAR - 1,value)
		else if(equali(key,"variants"))
			uni_variants(u,value)
		else if(!equali(key,"icon"))
			log_amx("[ARP] uniforms: [%s]: the key ^"%s^" is not known: skipped.",g_UName[u],key)
	}

	uni_close(u)
	fclose(f)

	log_amx("[ARP] uniforms: %d uniform%s read from %s.",g_UNum,g_UNum == 1 ? "" : "s",path)
}

// the section that ends: kept when it is whole, else forgotten (it is always the last one made)
uni_close(u)
{
	if(u < 0 || u != g_UNum - 1)
		return

	new why[64]
	why[0] = 0

	if(!g_UName[u][0] || contain(g_UName[u],"|") != -1)
		copy(why,63,"its name is empty or holds a |")
	else if(g_UCustom[u] && g_USpace[u])
		copy(why,63,"custom 1 and space 1 together")
	else if(!g_UCustom[u] && !g_USpace[u] && (g_UFaction[u] < ARP_H9_TEAM_FIRST || g_UFaction[u] > ARP_H9_TEAMS))
		copy(why,63,"no faction (msr, ins or pro)")
	else if(!g_UCustom[u] && !g_USrc[u][0])
		copy(why,63,"no models")
	else if(g_USpace[u] && (!g_UMale[u][0] || !g_UFemale[u][0]))
		copy(why,63,"a space suit needs a male and a female line")
	else
	{
		for(new o;o < u;o++)
			if(equali(g_UName[o],g_UName[u]))
				copy(why,63,"a uniform of that name is above it")
	}

	if(why[0])
	{
		log_amx("[ARP] uniforms: [%s] is skipped: %s.",g_UName[u],why)
		g_UNum--
		return
	}

	if(!g_USpace[u])
		g_USoft[u] = 0

	// custom clothing and space suits are no disguise
	if(g_UCustom[u] || g_USpace[u])
		g_UAnyone[u] = 0

	if(!g_UCover[u][0])
		copy(g_UCover[u],32,g_UFaction[u] == ARP_H9_TEAM_MSR ? "Republic soldier" : g_UFaction[u] == ARP_H9_TEAM_INSURRECTION ? "Insurgent" : "Citizen")

	if(!g_UDesc[u][0])
		copy(g_UDesc[u],63,"A uniform. Use it to put it on.")
}

uni_faction(const value[])
{
	if(equali(value,"msr") || equali(value,"1") || equali(value,"Middle Sea Republic") || equali(value,"republic"))
		return ARP_H9_TEAM_MSR
	if(equali(value,"ins") || equali(value,"2") || equali(value,"Insurrection") || equali(value,"insurgent"))
		return ARP_H9_TEAM_INSURRECTION
	if(equali(value,"pro") || equali(value,"3") || equali(value,"Proletarians") || equali(value,"proletarian"))
		return ARP_H9_TEAM_PROLETARIAN

	return 0
}

// "suffix=Label;suffix=Label;..."
uni_variants(u,const value[])
{
	static rest[UNI_LIST + 160],carry[UNI_LIST + 160]
	new piece[UNI_VAR * 2 + 2],pos

	copy(rest,charsmax(rest),value)
	g_UVarNum[u] = 0

	while(rest[0])
	{
		strtok(rest,piece,charsmax(piece),carry,charsmax(carry),';')
		copy(rest,charsmax(rest),carry)
		trim(piece)

		if(!piece[0])
			continue

		pos = contain(piece,"=")
		if(pos < 1 || !piece[pos + 1])
		{
			log_amx("[ARP] uniforms: [%s]: the variant ^"%s^" is no suffix=label: skipped.",g_UName[u],piece)
			continue
		}

		if(g_UVarNum[u] >= UNI_VARS)
		{
			log_amx("[ARP] uniforms: [%s]: more than %d variants: the rest are skipped.",g_UName[u],UNI_VARS)
			break
		}

		new v = g_UVarNum[u]++
		copy(g_UVarSuf[u][v],min(pos,UNI_VAR - 1),piece)
		trim(g_UVarSuf[u][v])
		copy(g_UVarLab[u][v],UNI_VAR - 1,piece[pos + 1])
		trim(g_UVarLab[u][v])
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the models of a uniform

uni_hash(const s[])
{
	new h = 5381,i
	while(s[i])
		h = h * 33 + tolower(s[i++])

	return h ? h : 1
}

// a uniform's list as text: the cvar it names, or the list it is
uni_source(u,out[],len)
{
	if(contain(g_USrc[u],";") == -1)
	{
		new p = get_cvar_pointer(g_USrc[u])
		if(p)
		{
			get_pcvar_string(p,out,len)
			return
		}
	}

	copy(out,len,g_USrc[u])
}

// the installed models of a uniform's list, grouped by base: parsed again only when the list changed; returns how many models it holds
uni_parse(u)
{
	static now[UNI_LIST],rest[UNI_LIST],carry[UNI_LIST]
	uni_source(u,now,UNI_LIST - 1)

	new h = uni_hash(now)
	if(h == g_UHash[u])
		return g_UMCount[u]

	g_UHash[u] = h
	g_UMCount[u] = 0
	g_UBCount[u] = 0

	new piece[UNI_NAME],path[96],a[UNI_NAME],b[UNI_NAME],len,v,best,bestlen,sl,base,m
	copy(rest,UNI_LIST - 1,now)

	while(rest[0] && g_UMCount[u] < UNI_MODELS)
	{
		strtok(rest,piece,UNI_NAME - 1,carry,UNI_LIST - 1,';')
		copy(rest,UNI_LIST - 1,carry)
		trim(piece)

		if(!piece[0])
			continue

		formatex(path,95,"models/player/%s/%s.mdl",piece,piece)
		if(!file_exists(path))
			continue

		// the same name twice (in any letter case) counts once
		for(m = 0;m < g_UMCount[u];m++)
			if(equali(g_UModel[u][m],piece))
				break
		if(m < g_UMCount[u])
			continue

		// the longest suffix the name ends in is its variant; none: the base itself
		len = strlen(piece)
		best = 0
		bestlen = 0
		for(v = 0;v < g_UVarNum[u];v++)
		{
			sl = strlen(g_UVarSuf[u][v])
			if(sl > 0 && sl < len && sl > bestlen && equali(piece[len - sl],g_UVarSuf[u][v]))
			{
				best = v + 1
				bestlen = sl
			}
		}

		// its base: one already seen with the same name (in any letter case), else a new one
		copy(a,len - bestlen,piece)
		for(base = 0;base < g_UBCount[u];base++)
		{
			if(g_UBLen[u][base] != len - bestlen)
				continue

			copy(b,g_UBLen[u][base],g_UModel[u][g_UBFirst[u][base]])
			if(equali(a,b))
				break
		}

		if(base < g_UBCount[u])
		{
			// a base has each variant once (RepuTengu_dust and reputengu_dust are one)
			for(m = 0;m < g_UMCount[u];m++)
				if(g_UMBase[u][m] == base && g_UMVar[u][m] == best)
					break
			if(m < g_UMCount[u])
				continue
		}
		else
		{
			base = g_UBCount[u]++
			g_UBFirst[u][base] = g_UMCount[u]
			g_UBLen[u][base] = len - bestlen
		}

		m = g_UMCount[u]++
		copy(g_UModel[u][m],UNI_NAME - 1,piece)
		g_UMBase[u][m] = base
		g_UMVar[u][m] = best
	}

	uni_add_women(u)

	return g_UMCount[u]
}

// a uniform of a faction whose list has no female model: her faction's female models, each a base of its own, so that a woman is never put in a man's
uni_add_women(u)
{
	if(g_USpace[u] || g_UCustom[u])
		return

	for(new m;m < g_UMCount[u];m++)
		if(containi(g_UModel[u][m],"fem") != -1)
			return

	new const names[][] = {"","arp_h9_models_msr","arp_h9_models_ins","arp_h9_models_pro"}
	if(g_UFaction[u] < 1 || g_UFaction[u] >= sizeof(names))
		return

	static list[UNI_LIST],rest[UNI_LIST],carry[UNI_LIST]
	new piece[UNI_NAME],path[96]
	get_cvar_string(names[g_UFaction[u]],list,UNI_LIST - 1)
	copy(rest,UNI_LIST - 1,list)

	while(rest[0] && g_UMCount[u] < UNI_MODELS && g_UBCount[u] < UNI_MODELS)
	{
		strtok(rest,piece,UNI_NAME - 1,carry,UNI_LIST - 1,';')
		copy(rest,UNI_LIST - 1,carry)
		trim(piece)
		if(!piece[0] || containi(piece,"fem") == -1)
			continue

		formatex(path,95,"models/player/%s/%s.mdl",piece,piece)
		if(!file_exists(path))
			continue

		new b = g_UBCount[u]++,m = g_UMCount[u]++
		g_UBFirst[u][b] = m
		g_UBLen[u][b] = strlen(piece)
		copy(g_UModel[u][m],UNI_NAME - 1,piece)
		g_UMBase[u][m] = b
		g_UMVar[u][m] = 0
	}
}

// ---------------------------------------------------------------------------------------------------------------------- gender

// his look: the model he had before any uniform (the force keeps it), else the one he has
uni_look(id,out[],len)
{
	out[0] = 0
	if(g_Worn[id] && g_HaveForce && ARP_H9_UniformBefore(id,out,len) && out[0])
		return
	get_user_info(id,"model",out,len)
}

// 0 a man, 1 a woman, 2 a blond woman: his character's gender (ARP_H9Central) where it is known, else his look; blond by the look ("bfem")
uni_sex(id)
{
	new look[UNI_NAME]
	uni_look(id,look,UNI_NAME - 1)

	new female = g_Gender[id] >= 0 ? g_Gender[id] : (containi(look,"fem") != -1 ? 1 : 0)
	if(!female)
		return 0

	return containi(look,"bfem") != -1 ? 2 : 1
}

// whether the picker shows model m to a wearer of that sex: a man the models without "fem", a woman those with it; a blond woman the "bfem" ones and a woman
// the others, where the list has both. A list without any model of his gender shows him all.
bool:uni_shows(u,m,sex)
{
	if(g_USpace[u] || g_UCustom[u])
		return true

	new have[3]
	for(new k;k < g_UMCount[u];k++)
		have[uni_model_sex(g_UModel[u][k])]++

	new mine = uni_model_sex(g_UModel[u][m])
	if(!sex)
		return !have[0] || mine == 0
	if(!have[1] && !have[2])
		return true
	if(sex == 2)
		return have[2] ? mine == 2 : mine == 1
	return have[1] ? mine == 1 : mine == 2
}

uni_model_sex(const model[])
{
	if(containi(model,"bfem") != -1)
		return 2

	return containi(model,"fem") != -1 ? 1 : 0
}

// ARP_H9Central (callfunc): the character's gender, 0 male, 1 female, -1 not known; and the air of his space suit in tenths of a percent, -1 for none kept
public H9Central_SpaceLoad(id,gender,air)
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_Gender[id] = gender == 0 || gender == 1 ? gender : -1
	if(air >= 0)
	{
		g_AirSeq[id]++
		g_Air[id] = float(clamp(air,0,1000)) / 10.0
		g_AirSaved[id] = clamp(air,0,1000)
	}

	return 1
}

// the air for the central character's data, in tenths: -1 while none is known yet
public H9Central_SpaceGet(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_AirSaved[id] < 0)
		return -1

	return floatround(g_Air[id] * 10.0)
}

uni_base_name(u,base,out[],len)
	copy(out,min(len,g_UBLen[u][base]),g_UModel[u][g_UBFirst[u][base]])

uni_var_label(u,v,out[],len)
	copy(out,len,v ? g_UVarLab[u][v - 1] : g_UClean[u])

// the models of a base that the picker shows a wearer of that sex (all: -1)
uni_base_size(u,base,sex = -1)
{
	new n
	for(new m;m < g_UMCount[u];m++)
		if(g_UMBase[u][m] == base && (sex < 0 || uni_shows(u,m,sex)))
			n++

	return n
}

bool:uni_base_shown(u,base,sex)
	return uni_base_size(u,base,sex) > 0

// the model's place in the uniform's parsed list, -1 when it is not there
uni_model_index(u,const model[])
{
	uni_parse(u)

	for(new m;m < g_UMCount[u];m++)
		if(equali(g_UModel[u][m],model))
			return m

	return -1
}

uni_by_item(itemid)
{
	for(new u;u < g_UNum;u++)
		if(g_UItem[u] && g_UItem[u] == itemid)
			return u

	return -1
}

uni_by_name(const name[])
{
	for(new u;u < g_UNum;u++)
		if(equali(g_UName[u],name))
			return u

	return -1
}

// ---------------------------------------------------------------------------------------------------------------------- the rule

uni_team(id)
	return g_HaveForce ? ARP_H9_UniformTeam(id) : pev(id,pev_team)

bool:uni_rule()
	return get_pcvar_num(p_On) && g_HaveForce && ARP_H9_UniformRule()

// whether a member of team may wear the uniform: its own faction; a disguise ("anyone") any faction while arp_h9_uniforms_disguise is 1
bool:uni_allowed(u,team)
{
	if(g_UCustom[u] || g_USpace[u])
		return true

	if(team < ARP_H9_TEAM_FIRST || team > ARP_H9_TEAMS)
		return false

	if(team == g_UFaction[u])
		return true

	return g_UAnyone[u] && get_pcvar_num(p_Disguise)
}

// a uniform of one job (the job line): whether that job is his
bool:uni_job(id,u)
{
	if(!g_UJob[u][0])
		return true

	new job[33],num = ARP_GetUserJobId(id)
	if(ARP_ValidJobId(num))
		ARP_GetJobName(num,job,32)

	return bool:equali(job,g_UJob[u])
}

// ARP_Core and others (callfunc): the faction whose uniform he wears for everybody to see, when it is his own; 0 for none. Without an item of the kind (a bot, or
// a server where the faction's models need no uniform) the model of his faction's list is the uniform.
public H9_UniformSide(id,unused)
{
	#pragma unused unused
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	new team = uni_team(id)
	if(team != ARP_H9_TEAM_MSR && team != ARP_H9_TEAM_INSURRECTION)
		return 0

	if(g_Worn[id])
	{
		new u = g_Worn[id] - 1
		return !g_UCustom[u] && !g_USpace[u] && g_UFaction[u] == team ? team : 0
	}

	static list[UNI_LIST]
	new model[UNI_NAME]
	get_user_info(id,"model",model,UNI_NAME - 1)
	get_cvar_string(team == ARP_H9_TEAM_MSR ? "arp_h9_models_msr" : "arp_h9_models_ins",list,UNI_LIST - 1)

	return uni_in_list(list,model) ? team : 0
}

// whether he may put the uniform on now; say: tell him why not
bool:uni_can_use(id,u,bool:say)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return false

	if(g_USpace[u] ? !get_pcvar_num(p_Space) : !get_pcvar_num(p_On))
	{
		if(say)
			client_print(id,print_chat,g_USpace[u] ? "[ARP] Space suits are switched off on this server." : "[ARP] Uniforms are switched off on this server.")
		return false
	}

	if(g_UCustom[u] && !get_pcvar_num(p_Custom))
	{
		if(say)
			client_print(id,print_chat,"[ARP] Custom clothing is switched off on this server.")
		return false
	}

	if(!g_HaveForce || (!g_USpace[u] && !ARP_H9_UniformRule()))
	{
		if(say)
			client_print(id,print_chat,g_HaveForce ? "[ARP] Uniforms can be worn only while the faction models are in force (arp_h9_forcemodel 1)." : "[ARP] Clothes cannot be changed here: ARP_ForceModel is not loaded.")
		return false
	}

	if(!is_user_alive(id))
	{
		if(say)
			client_print(id,print_chat,"[ARP] You cannot change clothes while you are dead.")
		return false
	}

	if(ARP_GetUserItemNum(id,g_UItem[u]) < 1)
	{
		if(say)
			client_print(id,print_chat,"[ARP] You do not have the %s.",g_UName[u])
		return false
	}

	new team = uni_team(id)
	if(!uni_allowed(u,team))
	{
		if(say)
		{
			new faction[40]
			ARP_H9_TeamName(g_UFaction[u],faction,39)

			if(team < ARP_H9_TEAM_FIRST || team > ARP_H9_TEAMS)
				client_print(id,print_chat,"[ARP] You are on no faction now: the %s cannot be worn.",g_UName[u])
			else if(g_UAnyone[u])
				client_print(id,print_chat,"[ARP] Disguises are switched off on this server: only the %s may wear the %s.",faction,g_UName[u])
			else
				client_print(id,print_chat,"[ARP] Only the %s may wear the %s.",faction,g_UName[u])
		}
		return false
	}

	if(!uni_job(id,u))
	{
		if(say)
			client_print(id,print_chat,"[ARP] Only the %s may wear the %s.",g_UJob[u],g_UName[u])
		return false
	}

	if(!g_UCustom[u] && !uni_parse(u))
	{
		if(say)
			client_print(id,print_chat,"[ARP] None of the %s's models is installed on this server.",g_UName[u])
		return false
	}

	return true
}

// ARP_NPCs (callfunc): a recruiting office gives him the uniform of its faction; one at a time
public H9_UniformIssue(id,team)
{
	if(!is_user_alive(id) || is_user_bot(id))
		return 0

	// the uniform of his job when there is one, else the plain one
	new u = g_UNum
	for(new o;o < g_UNum;o++)
		if(g_UFaction[o] == team && !g_UAnyone[o] && !g_UCustom[o] && !g_USpace[o] && g_UItem[o] && uni_job(id,o) && (u >= g_UNum || (g_UJob[o][0] && !g_UJob[u][0])))
			u = o

	if(u >= g_UNum || !get_pcvar_num(p_On))
	{
		client_print(id,print_chat,"[ARP] This office has no uniforms.")
		return 0
	}
	if(ARP_GetUserItemNum(id,g_UItem[u]) > 0)
	{
		client_print(id,print_chat,"[ARP] You have the %s already. Use it to put it on.",g_UName[u])
		return 0
	}
	if(!ARP_SetUserItemNum(id,g_UItem[u],1))
	{
		client_print(id,print_chat,"[ARP] You have no room for the %s.",g_UName[u])
		return 0
	}
	client_print(id,print_chat,"[ARP] You have been given the %s. Use it to put it on.",g_UName[u])

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- wearing

uni_wear(id,u,m,bool:quiet)
{
	new model[UNI_NAME],prev = g_Worn[id]
	copy(model,UNI_NAME - 1,g_UModel[u][m])

	if(!ARP_H9_UniformModelOn(id,model))
	{
		if(!quiet)
			client_print(id,print_chat,"[ARP] The %s cannot be worn now.",g_UName[u])
		return 0
	}
	if(!quiet)
		uni_sound(id,true)

	g_Worn[id] = u + 1
	g_Cover[id] = true
	copy(g_WornModel[id],UNI_NAME - 1,model)
	g_PendName[id][0] = 0
	g_PendModel[id][0] = 0

	new base[UNI_NAME],label[UNI_VAR]
	uni_base_name(u,g_UMBase[u][m],base,UNI_NAME - 1)
	uni_var_label(u,g_UMVar[u][m],label,UNI_VAR - 1)

	if(quiet)
		client_print(id,print_chat,"[ARP] You are wearing your %s: %s (%s).",g_UName[u],base,label)
	else if(prev && prev != u + 1)
		client_print(id,print_chat,"[ARP] You take off the %s and put on the %s: %s (%s).",g_UName[prev - 1],g_UName[u],base,label)
	else
		client_print(id,print_chat,"[ARP] You put on the %s: %s (%s).",g_UName[u],base,label)

	if(uni_hidden(id))
		client_print(id,print_chat,"[ARP] You pass for: %s. It ends when you hurt somebody, are searched or die.",g_UCover[u])

	return 1
}

// whether he passes for somebody else now
bool:uni_hidden(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Cover[id] || !g_Worn[id] || !is_user_alive(id) || !get_pcvar_num(p_Hide) || !get_pcvar_num(p_Disguise))
		return false

	new u = g_Worn[id] - 1

	return g_UAnyone[u] && uni_team(id) != g_UFaction[u]
}

// his disguise is seen through, until he puts it on again
uni_blow(id,const why[])
{
	if(!uni_hidden(id))
		return

	g_Cover[id] = false
	client_print(id,print_chat,"[ARP] %s: people know who you are again.",why)
}

public ARP_H9_CoverAsk(id,name[33])
{
	if(!uni_hidden(id))
		return 0

	copy(name,32,g_UCover[g_Worn[id] - 1])

	return g_UFaction[g_Worn[id] - 1]
}

public EventSearch(Name[],Data[],Len)
{
	#pragma unused Name,Len

	uni_blow(Data[1],"You are searched")

	return PLUGIN_CONTINUE
}

// The game library sends no Damage message, so the damage itself is watched: who takes health from somebody is known again
public HurtBefore(id,inflictor,by,Float:damage,bits)
	pev(id,pev_health,g_Health)

public HurtAfter(id,inflictor,by,Float:damage,bits)
{
	new Float:now
	pev(id,pev_health,now)
	if(now < g_Health && by != id && by >= 1 && by <= MAX_PLAYERS && is_user_connected(by))
		uni_blow(by,"You hurt somebody")
}

// ARP_H9Shielding: a player's combat shielding took a blow of another's
public ARP_H9_ShieldTook(id,by)
	uni_blow(by,"You hurt somebody")

public EventDeath()
{
	new by = read_data(1),id = read_data(2)
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Cover[id] = false

	if(by != id && by >= 1 && by <= MAX_PLAYERS && is_user_connected(by))
		uni_blow(by,"You killed somebody")
}

// takes the worn uniform off and gives the model back; the caller says why
uni_off(id)
{
	if(!g_Worn[id])
		return 0

	if(g_DiedIn[id])
		g_DiedIn[id] = false
	else
		uni_sound(id,false)
	g_Worn[id] = 0
	g_Cover[id] = false
	g_WornModel[id][0] = 0

	if(g_HaveForce && is_user_connected(id))
		ARP_H9_UniformModelOff(id)

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- custom clothing

// asks him for a model: the chat line opens, and what he types comes to CmdClothes
uni_ask(id,u)
{
	g_PickU[id] = u
	g_Ask[id] = u + 1

	client_print(id,print_chat,"[ARP] Type the name of the model you want to wear (a folder of models/player), then press Enter. A faction's own models are not allowed.")
	client_cmd(id,"messagemode arp_h9_clothes")
}

public CmdClothes(id)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || !g_Ask[id])
		return PLUGIN_HANDLED

	new u = g_Ask[id] - 1,model[64],why[96]
	g_Ask[id] = 0

	read_args(model,63)
	remove_quotes(model)
	trim(model)

	if(!model[0] || u < 0 || u >= g_UNum || !g_UCustom[u] || !uni_can_use(id,u,true))
		return PLUGIN_HANDLED

	if(!uni_custom_ok(model,why,95))
	{
		client_print(id,print_chat,"[ARP] %s",why)
		return PLUGIN_HANDLED
	}

	uni_wear_custom(id,u,model,false)

	return PLUGIN_HANDLED
}

// whether the model may be worn as custom clothing: a model folder of this server that belongs to no faction; why: what is wrong with it
bool:uni_custom_ok(const model[],why[],len)
{
	new n = strlen(model)
	if(n < 1 || n >= UNI_NAME)
	{
		copy(why,len,"That is not the name of a model.")
		return false
	}

	for(new i;i < n;i++)
		if(!isalnum(model[i]) && model[i] != '_' && model[i] != '-')
		{
			copy(why,len,"A model's name holds letters, digits, _ and - only.")
			return false
		}

	new path[96]
	formatex(path,95,"models/player/%s/%s.mdl",model,model)
	if(!file_exists(path))
	{
		copy(why,len,"That model is not installed on this server.")
		return false
	}

	static list[UNI_LIST]
	new const names[][] = {"arp_h9_models_msr","arp_h9_models_ins","arp_h9_models_pro"}

	for(new i;i < sizeof(names);i++)
	{
		get_cvar_string(names[i],list,UNI_LIST - 1)
		if(uni_in_list(list,model))
		{
			copy(why,len,"That model belongs to a faction: only its uniform puts it on.")
			return false
		}
	}

	get_pcvar_string(p_CustomBlock,list,UNI_LIST - 1)
	if(uni_in_list(list,model))
	{
		copy(why,len,"That model is not allowed here.")
		return false
	}

	return true
}

// whether a name is in a list of names split by ";" (letter case does not matter)
bool:uni_in_list(const list[],const model[])
{
	static rest[UNI_LIST],carry[UNI_LIST]
	new piece[UNI_NAME]

	copy(rest,UNI_LIST - 1,list)

	while(rest[0])
	{
		strtok(rest,piece,UNI_NAME - 1,carry,UNI_LIST - 1,';')
		copy(rest,UNI_LIST - 1,carry)
		trim(piece)

		if(piece[0] && equali(piece,model))
			return true
	}

	return false
}

uni_wear_custom(id,u,const model[],bool:quiet)
{
	new put[UNI_NAME],prev = g_Worn[id]
	copy(put,UNI_NAME - 1,model)

	if(!ARP_H9_UniformModelOn(id,put))
	{
		if(!quiet)
			client_print(id,print_chat,"[ARP] The %s cannot be worn now.",g_UName[u])
		return 0
	}
	if(!quiet)
		uni_sound(id,true)

	g_Worn[id] = u + 1
	g_Cover[id] = false
	copy(g_WornModel[id],UNI_NAME - 1,put)
	g_PendName[id][0] = 0
	g_PendModel[id][0] = 0

	if(quiet)
		client_print(id,print_chat,"[ARP] You are wearing your %s: %s.",g_UName[u],put)
	else if(prev && prev != u + 1)
		client_print(id,print_chat,"[ARP] You take off the %s and put on the %s: %s.",g_UName[prev - 1],g_UName[u],put)
	else
		client_print(id,print_chat,"[ARP] You put on the %s: %s.",g_UName[u],put)

	return 1
}

// the item's handler: the picker, or the menu of the uniform he wears
public _Uniform(id,ItemId)
{
	new u = uni_by_item(ItemId)
	if(u < 0)
		return PLUGIN_HANDLED

	if(g_Worn[id] == u + 1)
	{
		uni_worn_menu(id)
		return PLUGIN_HANDLED
	}

	if(!uni_can_use(id,u,true))
		return PLUGIN_HANDLED

	if(g_USpace[u])
		uni_wear_space(id,u,false)
	else
		uni_base_menu(id,u)

	return PLUGIN_HANDLED
}

// the suit for his look: the longest look of the map line that his look's name holds, when it is his gender's; else male, female or blond by his gender.
// out: the model; false when it is the one for his gender (no suit is made for his look)
bool:uni_space_pick(id,u,out[],len)
{
	new look[UNI_NAME]
	uni_look(id,look,UNI_NAME - 1)

	return uni_space_for(u,look,uni_sex(id),out,len)
}

// the same for a look and a sex (0 a man, 1 a woman, 2 a blond woman)
bool:uni_space_for(u,const look[],sex,out[],len)
{
	static rest[UNI_MAP],carry[UNI_MAP]
	new piece[80],from[UNI_NAME],to[UNI_NAME],best,bestsex,pos
	out[0] = 0

	// a suit already (custom clothing in one, or one kept): his gender's own
	if(uni_model_index(u,look) >= 0 && (uni_suit_sex(u,look) != 0) == (sex != 0))
	{
		copy(out,len,look)
		return true
	}

	copy(rest,UNI_MAP - 1,g_UMap[u])
	while(rest[0])
	{
		strtok(rest,piece,charsmax(piece),carry,UNI_MAP - 1,';')
		copy(rest,UNI_MAP - 1,carry)
		trim(piece)
		pos = contain(piece,"=")
		if(pos < 1)
			continue
		copy(from,min(pos,UNI_NAME - 1),piece)
		trim(from)
		copy(to,UNI_NAME - 1,piece[pos + 1])
		trim(to)
		if(from[0] && to[0] && strlen(from) > best && containi(look,from) != -1)
		{
			best = strlen(from)
			bestsex = uni_model_sex(from)
			copy(out,len,to)
		}
	}

	// the suit of a look is of the look's gender
	if(best && (bestsex != 0) == (sex != 0))
		return true

	copy(out,len,sex == 2 && g_UBlond[u][0] ? g_UBlond[u] : sex ? g_UFemale[u] : g_UMale[u])

	return false
}

// a suit's gender: its male, female or blond line, else its name
uni_suit_sex(u,const suit[])
{
	if(equali(suit,g_UMale[u]))
		return 0
	if(g_UBlond[u][0] && equali(suit,g_UBlond[u]))
		return 2
	if(equali(suit,g_UFemale[u]))
		return 1

	return uni_model_sex(suit)
}

uni_wear_space(id,u,bool:quiet)
{
	new suit[UNI_NAME],look[UNI_NAME],path[96],prev = g_Worn[id]
	new bool:made = uni_space_pick(id,u,suit,UNI_NAME - 1)
	uni_look(id,look,UNI_NAME - 1)

	formatex(path,95,"models/player/%s/%s.mdl",suit,suit)
	if(!suit[0] || !file_exists(path))
	{
		if(!quiet)
			client_print(id,print_chat,"[ARP] The %s's model (%s) is not installed on this server.",g_UName[u],suit)
		return 0
	}

	if(!ARP_H9_UniformModelOn(id,suit,1))
	{
		if(!quiet)
			client_print(id,print_chat,"[ARP] The %s cannot be worn now.",g_UName[u])
		return 0
	}
	if(!quiet)
		uni_sound(id,true)

	g_Worn[id] = u + 1
	g_Cover[id] = false
	copy(g_WornModel[id],UNI_NAME - 1,suit)
	g_PendName[id][0] = 0
	g_PendModel[id][0] = 0

	if(quiet)
		client_print(id,print_chat,"[ARP] You are wearing your %s (%s).",g_UName[u],suit)
	else if(prev && prev != u + 1)
		client_print(id,print_chat,"[ARP] You take off the %s and put on the %s (%s).",g_UName[prev - 1],g_UName[u],suit)
	else
		client_print(id,print_chat,"[ARP] You put on the %s (%s).",g_UName[u],suit)

	if(g_USoft[u] && !quiet)
	{
		soft_say(id)
		// put on with more in the store than it holds: nothing is lost until he breathes from it (vac_player)
		if(g_Air[id] > air_hold(u) + 0.05)
			client_print(id,print_chat,"[ARP] This suit holds %s. Extra air is lost once you breathe from it.",floatround(air_hold(u)) == 50 ? "half" : "less")
	}

	// a suit with no map line has one model a gender: nothing to say about his look
	if(!made && !quiet && g_UMap[u][0])
		client_print(id,print_chat,"[ARP] No space suit is made for your look (%s): you wear the nearest one for you.",look)

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- the menus

uni_base_menu(id,u)
{
	g_PickU[id] = u
	g_PickHash[id] = g_UHash[u]

	if(g_UCustom[u])
	{
		uni_ask(id,u)
		return
	}

	new sex = uni_sex(id),shown,last
	for(new b;b < g_UBCount[u];b++)
		if(uni_base_shown(u,b,sex))
		{
			shown++
			last = b
		}

	// one base: straight to its variants
	if(shown <= 1)
	{
		uni_variant_menu(id,u,shown ? last : 0)
		return
	}

	new title[64],text[80],info[8],base[UNI_NAME],n,worn = -1
	formatex(title,63,"%s: pick a model",g_UName[u])

	if(g_Worn[id] == u + 1)
	{
		new m = uni_model_index(u,g_WornModel[id])
		if(m >= 0)
			worn = g_UMBase[u][m]
	}

	new menu = menu_create(title,"UniBaseHandle")
	for(new b;b < g_UBCount[u];b++)
	{
		if(!uni_base_shown(u,b,sex))
			continue

		uni_base_name(u,b,base,UNI_NAME - 1)
		n = uni_base_size(u,b,sex)

		if(n > 1)
			formatex(text,79,"%s (%d)%s",base,n,b == worn ? " - worn" : "")
		else
			formatex(text,79,"%s%s",base,b == worn ? " - worn" : "")

		num_to_str(b,info,7)
		menu_additem(menu,text,info)
	}

	arpvgui_menu_display(id,menu,"arpuni.base",g_UName[u],"UniBaseHandle")
}

public UniBaseHandle(id,menu,item)
{
	if(item == MENU_EXIT)
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}

	new info[8],access,callback
	menu_item_getinfo(menu,item,access,info,7,_,_,callback)
	menu_destroy(menu)

	new u = g_PickU[id],b = str_to_num(info)
	if(u < 0 || u >= g_UNum || !uni_can_use(id,u,true))
		return PLUGIN_HANDLED

	// the list changed while the menu was up: it is shown again
	if(g_UHash[u] != g_PickHash[id] || b >= g_UBCount[u])
	{
		uni_base_menu(id,u)
		return PLUGIN_HANDLED
	}

	uni_variant_menu(id,u,b)

	return PLUGIN_HANDLED
}

uni_variant_menu(id,u,b)
{
	g_PickU[id] = u
	g_PickHash[id] = g_UHash[u]

	new only = -1,n,sex = uni_sex(id)
	for(new m;m < g_UMCount[u];m++)
		if(g_UMBase[u][m] == b && uni_shows(u,m,sex))
		{
			only = m
			n++
		}

	// one model: put on at once
	if(n == 1)
	{
		uni_wear(id,u,only,false)
		return
	}
	if(!n)
	{
		client_print(id,print_chat,"[ARP] The %s has no model for you.",g_UName[u])
		return
	}

	new base[UNI_NAME],title[64],label[UNI_VAR],text[64],info[8]
	uni_base_name(u,b,base,UNI_NAME - 1)
	formatex(title,63,"%s: pick a variant",base)

	new menu = menu_create(title,"UniVariantHandle")

	// in the order of the variants line, the base itself (Clean) first
	for(new v;v <= g_UVarNum[u];v++)
		for(new m;m < g_UMCount[u];m++)
		{
			if(g_UMBase[u][m] != b || g_UMVar[u][m] != v || !uni_shows(u,m,sex))
				continue

			uni_var_label(u,v,label,UNI_VAR - 1)
			formatex(text,63,"%s%s",label,(g_Worn[id] == u + 1 && equali(g_WornModel[id],g_UModel[u][m])) ? " - worn" : "")
			num_to_str(m,info,7)
			menu_additem(menu,text,info)
		}

	arpvgui_menu_display(id,menu,"arpuni.variant",base,"UniVariantHandle")
}

public UniVariantHandle(id,menu,item)
{
	if(item == MENU_EXIT)
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}

	new info[8],access,callback
	menu_item_getinfo(menu,item,access,info,7,_,_,callback)
	menu_destroy(menu)

	new u = g_PickU[id],m = str_to_num(info)
	if(u < 0 || u >= g_UNum || !uni_can_use(id,u,true))
		return PLUGIN_HANDLED

	if(g_UHash[u] != g_PickHash[id] || m >= g_UMCount[u])
	{
		uni_base_menu(id,u)
		return PLUGIN_HANDLED
	}

	uni_wear(id,u,m,false)

	return PLUGIN_HANDLED
}

uni_worn_menu(id)
{
	if(!g_Worn[id])
		return

	new u = g_Worn[id] - 1,title[96]
	formatex(title,95,"%s (worn: %s)",g_UName[u],g_WornModel[id])
	g_PickU[id] = u

	new menu = menu_create(title,"UniWornHandle")
	menu_additem(menu,"Take it off","0")
	if(g_UCustom[u])
		menu_additem(menu,"Type another model","1")
	else if(!g_USpace[u] && uni_parse(u) > 1)
		menu_additem(menu,"Pick another model","1")

	arpvgui_menu_display(id,menu,"arpuni.worn",g_UName[u],"UniWornHandle")
}

public UniWornHandle(id,menu,item)
{
	if(item == MENU_EXIT)
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}

	new info[8],access,callback
	menu_item_getinfo(menu,item,access,info,7,_,_,callback)
	menu_destroy(menu)

	if(!g_Worn[id] || g_Worn[id] - 1 != g_PickU[id])
		return PLUGIN_HANDLED

	new u = g_Worn[id] - 1
	if(str_to_num(info) == 0)
	{
		uni_off(id)
		client_print(id,print_chat,"[ARP] You take off the %s.",g_UName[u])
	}
	else if(uni_can_use(id,u,true))
		uni_base_menu(id,u)

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- commands

public CmdUniform(id)
{
	if(!is_user_connected(id))
		return PLUGIN_HANDLED

	if(g_Worn[id])
	{
		uni_worn_menu(id)
		return PLUGIN_HANDLED
	}

	new have[192],n
	for(new u;u < g_UNum;u++)
		if(g_UItem[u] && ARP_GetUserItemNum(id,g_UItem[u]) > 0)
			n += formatex(have[n],191 - n,"%s%s",n ? ", " : "",g_UName[u])

	if(n)
		client_print(id,print_chat,"[ARP] You wear no uniform. Use one from your items to put it on: %s.",have)
	else
		client_print(id,print_chat,"[ARP] You wear no uniform, and you have none.")

	return PLUGIN_HANDLED
}

public CmdUniformOff(id)
{
	if(!is_user_connected(id))
		return PLUGIN_HANDLED

	if(!g_Worn[id])
	{
		client_print(id,print_chat,"[ARP] You wear no uniform.")
		return PLUGIN_HANDLED
	}

	new u = g_Worn[id] - 1
	uni_off(id)
	client_print(id,print_chat,"[ARP] You take off the %s.",g_UName[u])

	return PLUGIN_HANDLED
}

// the server's console: the uniforms, their bases and variants, and who wears what
public CmdList()
{
	new base[UNI_NAME],label[UNI_VAR],faction[40],line[256],n

	server_print("[ARP] uniforms: arp_h9_uniforms %d, arp_h9_uniforms_disguise %d, ARP_ForceModel %s, the force's rule %s.",get_pcvar_num(p_On),get_pcvar_num(p_Disguise),
		g_HaveForce ? "loaded" : "NOT loaded",(g_HaveForce && ARP_H9_UniformRule()) ? "holds" : "does not hold")

	for(new u;u < g_UNum;u++)
	{
		if(g_UCustom[u])
		{
			server_print("  %s (item %d): custom clothing, any model that is installed and belongs to no faction (arp_h9_uniforms_custom %d)",g_UName[u],g_UItem[u],get_pcvar_num(p_Custom))
			continue
		}

		ARP_H9_TeamName(g_UFaction[u],faction,39)
		uni_parse(u)
		server_print("  %s (item %d): %s%s, %d models in %d bases, from %s",g_UName[u],g_UItem[u],faction,g_UAnyone[u] ? ", anyone (disguise)" : "",g_UMCount[u],g_UBCount[u],
			contain(g_USrc[u],";") == -1 ? g_USrc[u] : "its own list")

		for(new b;b < g_UBCount[u];b++)
		{
			uni_base_name(u,b,base,UNI_NAME - 1)
			n = formatex(line,255,"    %s:",base)
			for(new m;m < g_UMCount[u];m++)
				if(g_UMBase[u][m] == b)
				{
					uni_var_label(u,g_UMVar[u][m],label,UNI_VAR - 1)
					n += formatex(line[n],255 - n," %s (%s)",label,g_UModel[u][m])
				}
			server_print("%s",line)
		}
	}

	new name[32]
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue

		get_user_name(id,name,31)
		if(g_Worn[id])
			server_print("  %s wears the %s: %s",name,g_UName[g_Worn[id] - 1],g_WornModel[id])
		else if(g_PendName[id][0])
			server_print("  %s has the %s (%s) kept, not yet put on again",name,g_PendName[id],g_PendModel[id])
	}

	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- ARP's events

// the main HUD says the uniform he wears
public EventHud(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(Data[1] == HUD_PRIM && id >= 1 && id <= MAX_PLAYERS && g_Worn[id] && is_user_alive(id))
		ARP_AddHudItem(id,HUD_PRIM,0,"%s: %s%s",g_USpace[g_Worn[id] - 1] ? "Wearing" : "Uniform",g_UName[g_Worn[id] - 1],uni_hidden(id) ? " (disguised)" : "")

	// the OXYGEN panel: while he wears a space suit, on any map (the air goes on a vacuum map alone); without one on a vacuum map, where he chokes. Where there
	// is air on a vacuum map (a pressurised room or a ship, ARP_H9Air) it says so: without a suit he breathes the room's air, a full bar.
	if(Data[1] == HUD_SEC && id >= 1 && id <= MAX_PLAYERS && !g_AirOff[id] && is_user_alive(id) && ARP_PlayerReady(id) && get_pcvar_num(p_Space))
	{
		new bool:worn = g_Worn[id] && g_USpace[g_Worn[id] - 1],bool:airless = uni_airless()
		if(worn || airless)
		{
			new bool:suit = worn || vac_suited(id),bool:here = airless && g_InAir[id]
			if(suit)
			{
				new u = air_suit(id),bool:soft = u >= 0 && g_USoft[u],left[16],head[48]
				if(get_pcvar_num(p_Oxygen))
					air_left(id,left,charsmax(left))
				formatex(head,charsmax(head),"%s%s%s%s",soft ? "Softsuit" : "Space suit",here ? ": air here" : "",left[0] ? ", " : "",left)
				ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_OXYGEN_HEAD,head)
				ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_OXYGEN_BAR,"Air: %d / 100",get_pcvar_num(p_Oxygen) ? floatround(air_shown(id),floatround_ceil) : 100)
			}
			else if(here)
			{
				ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_OXYGEN_HEAD,"No space suit: air here")
				ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_OXYGEN_BAR,"Room air: 100 / 100")
			}
			else
			{
				ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_OXYGEN_HEAD,"No space suit")
				ARP_AddHudItemKind(id,HUD_SEC,0,HUDK_OXYGEN_BAR,"Air: 0 / 100")
			}
		}
	}

	return PLUGIN_CONTINUE
}

// the item menu's Description of a uniform he wears says so
public EventDescription(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0],u = uni_by_item(Data[1])
	if(u < 0 || id < 1 || id > MAX_PLAYERS)
		return PLUGIN_CONTINUE

	if(g_Worn[id] != u + 1)
	{
		// a softsuit's numbers are said before he puts it on, too
		if(!g_USoft[u])
			return PLUGIN_CONTINUE
		client_print(id,print_chat,"[ARP] %s",g_UDesc[u])
		soft_say(id)
		return PLUGIN_HANDLED
	}

	client_print(id,print_chat,"[ARP] %s",g_UDesc[u])
	client_print(id,print_chat,"[ARP] You are wearing it: %s.",g_WornModel[id])
	if(g_USoft[u])
		soft_say(id)

	return PLUGIN_HANDLED
}

// once a second: a worn uniform that may no longer be worn comes off; a kept one is put on again when it may be
public uni_tick()
{
	new Float:now = get_gametime(),bool:adventure = get_cvar_num("arp_h9_adventure_on") > 0,bool:airless = uni_airless()

	g_LowGrav = 1.0
	if(airless)
	{
		new Float:v = get_pcvar_float(p_VacGravity)
		if(v > 0.0 && v < 1.0)
			g_LowGrav = floatmax(float(floatround(v * 32.0)) / 32.0,0.0625)
		if(g_LowGrav < 1.0 && !g_GravHooked)
		{
			g_GravHooked = true
			register_forward(FM_PlayerPreThink,"VacThink",1)
			register_forward(FM_PlayerPostThink,"VacThink",1)
		}
	}

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
		{
			g_LowG[id] = false
			continue
		}

		new bool:air = airless && vac_air(id)
		g_InAir[id] = air
		vac_gravity(id,airless && !air)

		if(is_user_bot(id))
			continue

		if(airless)
			vac_player(id,now,air)

		if(g_Worn[id])
		{
			new u = g_Worn[id] - 1,team = uni_team(id)

			if(g_USpace[u] ? (!get_pcvar_num(p_Space) || !g_HaveForce) : (!get_pcvar_num(p_On) || !g_HaveForce || !ARP_H9_UniformRule()))
			{
				uni_off(id)
				client_print(id,print_chat,"[ARP] %s are off now: you take off the %s.",g_USpace[u] ? "Space suits" : "Uniforms",g_UName[u])
			}
			else if(g_UCustom[u] && !get_pcvar_num(p_Custom))
			{
				uni_off(id)
				client_print(id,print_chat,"[ARP] Custom clothing is off now: you take off the %s.",g_UName[u])
			}
			else if(ARP_GetUserItemNum(id,g_UItem[u]) < 1 && is_user_alive(id))
			{
				// dead, he keeps it on, so his body is drawn in it: it comes off once he is alive again
				uni_off(id)
				client_print(id,print_chat,"[ARP] Your %s leaves you: you take it off.",g_UName[u])
			}
			else if(team >= ARP_H9_TEAM_FIRST && team <= ARP_H9_TEAMS && !uni_allowed(u,team))
			{
				uni_off(id)
				client_print(id,print_chat,"[ARP] Your faction may not wear the %s: you take it off.",g_UName[u])
			}
			else if(ARP_PlayerReady(id) && !uni_job(id,u))
			{
				uni_off(id)
				client_print(id,print_chat,"[ARP] Only the %s may wear the %s: you take it off.",g_UJob[u],g_UName[u])
			}

			continue
		}

		// an adventure map has no teams to be put on: his character's faction is enough
		if(!g_Placed[id] && adventure && uni_team(id) > 0)
			g_Placed[id] = true

		if(!g_PendName[id][0] || !ARP_PlayerReady(id) || !is_user_alive(id))
			continue

		new u = uni_by_name(g_PendName[id])
		if(u < 0)
		{
			log_amx("[ARP] uniforms: a kept uniform, ^"%s^", is not on this server: let go.",g_PendName[id])
			g_PendName[id][0] = 0
			continue
		}

		// a space suit needs no team and no force; any other uniform both
		if(g_USpace[u])
		{
			if(get_pcvar_num(p_Space) && g_HaveForce && uni_can_use(id,u,false) && uni_wear_space(id,u,true))
				continue
		}
		else if(!g_Placed[id] || !uni_rule())
			continue

		new m,why[64]
		if(g_USpace[u])
			m = -1
		else if(g_UCustom[u])
			m = uni_custom_ok(g_PendModel[id],why,63) ? 0 : -1
		else
			m = uni_model_index(u,g_PendModel[id])

		if(m >= 0 && !g_USpace[u] && uni_can_use(id,u,false))
		{
			if(g_UCustom[u])
				uni_wear_custom(id,u,g_PendModel[id],true)
			else
				uni_wear(id,u,m,true)
			continue
		}

		if(now - g_PendSince[id] < UNI_GRACE)
			continue

		if(g_USpace[u])
			client_print(id,print_chat,"[ARP] Your %s could not be put on again: you are not wearing it.",g_UName[u])
		else if(m < 0)
			client_print(id,print_chat,"[ARP] The model of your %s (%s) is no longer offered: use the uniform to pick another.",g_UName[u],g_PendModel[id])
		else
			client_print(id,print_chat,"[ARP] Your %s could not be put on again: you are not wearing it.",g_UName[u])

		g_PendName[id][0] = 0
		g_PendModel[id][0] = 0
	}
}

uni_keep(id,const name[],const model[])
{
	copy(g_PendName[id],UNI_ITEM - 1,name)
	copy(g_PendModel[id],UNI_NAME - 1,model)
	g_PendSince[id] = get_gametime()
}

// ---------------------------------------------------------------------------------------------------------------------- the table

// the character key, as ARP_Inventory keeps its arrangement under: none for a bot or an authid ARP saves no character under
uni_db_key(id,key[],len)
{
	key[0] = 0

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return

	new authid[36]
	get_user_authid(id,authid,35)
	ARP_GetUserKey(id,key,len)

	if(equal(key,authid) && (containi(key,"PENDING") != -1 || containi(key,"LAN") != -1 || equali(key,"STEAM_0:0") || containi(key,"UNKNOWN") != -1))
		key[0] = 0
}

uni_db_fail(const what[],const why[])
{
	if(get_gametime() >= g_DbFailUntil)
		log_amx("[ARP] uniforms: the database failed (%s: %s): worn uniforms are not read or kept for now.",what,why)

	g_DbFailUntil = get_gametime() + 60.0
}

bool:uni_db_ready()
{
	if(get_gametime() < g_DbFailUntil || ARP_SqlHandle() == Empty_Handle)
		return false

	if(g_DbMade)
		return true

	new err,msg[128],Handle:db = SQL_Connect(ARP_SqlHandle(),err,msg,127)
	if(db == Empty_Handle || err)
	{
		uni_db_fail("connect",msg)
		return false
	}

	new query[300]
	if(ARP_SqlMode() == MYSQL)
		formatex(query,299,"CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),uniform VARCHAR(64),model VARCHAR(64),updated INT(11),UNIQUE KEY (authid))",g_DbTable)
	else
		formatex(query,299,"CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),uniform VARCHAR(64),model VARCHAR(64),updated INT(11),UNIQUE (authid))",g_DbTable)

	new Handle:st = SQL_PrepareQuery(db,"%s",query),bool:ok = SQL_Execute(st) ? true : false
	if(!ok)
		SQL_QueryError(st,msg,127)
	SQL_FreeHandle(st)

	// the air of the space suit (section 12 of docs\ARP_UNIFORMS.txt): air in tenths of a percent
	if(ok)
	{
		if(ARP_SqlMode() == MYSQL)
			formatex(query,299,"CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),air INT(11),updated INT(11),UNIQUE KEY (authid))",g_AirTable)
		else
			formatex(query,299,"CREATE TABLE IF NOT EXISTS %s (authid VARCHAR(36),air INT(11),updated INT(11),UNIQUE (authid))",g_AirTable)
		st = SQL_PrepareQuery(db,"%s",query)
		ok = SQL_Execute(st) ? true : false
		if(!ok)
			SQL_QueryError(st,msg,127)
		SQL_FreeHandle(st)
	}

	SQL_FreeHandle(db)

	if(!ok)
	{
		uni_db_fail("create",msg)
		return false
	}

	g_DbMade = 1

	return true
}

// what he wears, or has kept, as "uniform|model" ("" for nothing)
uni_state(id,out[],len)
{
	if(g_Worn[id])
		formatex(out,len,"%s|%s",g_UName[g_Worn[id] - 1],g_WornModel[id])
	else if(g_PendName[id][0])
		formatex(out,len,"%s|%s",g_PendName[id],g_PendModel[id])
	else
		out[0] = 0
}

// ARP has loaded the character: his row is asked for
public EventReady(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || is_user_bot(id))
		return PLUGIN_CONTINUE

	g_DbSeq[id]++
	uni_db_key(id,g_DbKey[id],35)
	if(!g_DbKey[id][0] || !uni_db_ready())
		return PLUGIN_CONTINUE

	new key[72],query[260],data[3]
	copy(key,71,g_DbKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,259,"SELECT uniform,model FROM %s WHERE authid='%s'",g_DbTable,key)

	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = g_DbSeq[id]

	ARP_CleverQuery(ARP_SqlHandle(),"UniDbLoaded",query,data,3)

	formatex(query,259,"SELECT air FROM %s WHERE authid='%s'",g_AirTable,key)
	data[2] = ++g_AirSeq[id]
	ARP_CleverQuery(ARP_SqlHandle(),"AirDbLoaded",query,data,3)

	return PLUGIN_CONTINUE
}

public AirDbLoaded(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_AirSeq[id] != data[2])
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		uni_db_fail("read the air",error)
		return PLUGIN_CONTINUE
	}

	// a character with no row has a full suit
	new air = SQL_NumResults(query) > 0 ? clamp(SQL_ReadResult(query,0),0,1000) : 1000
	g_Air[id] = float(air) / 10.0
	g_AirSaved[id] = SQL_NumResults(query) > 0 ? air : 1000

	return PLUGIN_CONTINUE
}

public UniDbLoaded(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || get_user_userid(id) != data[1] || g_DbSeq[id] != data[2])
		return PLUGIN_CONTINUE

	if(failstate != TQUERY_SUCCESS || errnum)
	{
		uni_db_fail("read",error)
		return PLUGIN_CONTINUE
	}

	new name[UNI_ITEM],model[UNI_NAME]
	name[0] = 0
	model[0] = 0

	if(SQL_NumResults(query) > 0)
	{
		SQL_ReadResult(query,0,name,UNI_ITEM - 1)
		SQL_ReadResult(query,1,model,UNI_NAME - 1)
	}

	formatex(g_DbSaved[id],charsmax(g_DbSaved[]),"%s%s%s",name,name[0] ? "|" : "",name[0] ? model : "")

	if(name[0] && model[0] && !g_Worn[id])
		uni_keep(id,name,model)

	return PLUGIN_CONTINUE
}

// ARP saves the character: his row is written when what he wears changed
public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || !g_DbKey[id][0])
		return PLUGIN_CONTINUE

	air_save(id)

	new now[UNI_ITEM + UNI_NAME + 2]
	uni_state(id,now,charsmax(now))

	if(equal(now,g_DbSaved[id]) || !uni_db_ready())
		return PLUGIN_CONTINUE

	new name[UNI_ITEM * 2 + 2],model[UNI_NAME * 2 + 2],key[72],query[400]
	name[0] = 0
	model[0] = 0
	if(g_Worn[id])
	{
		copy(name,charsmax(name),g_UName[g_Worn[id] - 1])
		copy(model,charsmax(model),g_WornModel[id])
	}
	else if(g_PendName[id][0])
	{
		copy(name,charsmax(name),g_PendName[id])
		copy(model,charsmax(model),g_PendModel[id])
	}

	ARP_SqlEscape(name,charsmax(name))
	ARP_SqlEscape(model,charsmax(model))
	copy(key,71,g_DbKey[id])
	ARP_SqlEscape(key,71)

	if(ARP_SqlMode() == MYSQL)
		formatex(query,399,"REPLACE INTO %s (authid,uniform,model,updated) VALUES ('%s','%s','%s',%d)",g_DbTable,key,name,model,get_systime())
	else
		formatex(query,399,"INSERT OR REPLACE INTO %s (authid,uniform,model,updated) VALUES ('%s','%s','%s',%d)",g_DbTable,key,name,model,get_systime())

	copy(g_DbSaved[id],charsmax(g_DbSaved[]),now)
	ARP_CleverQuery(ARP_SqlHandle(),"UniDbSaved",query)

	return PLUGIN_CONTINUE
}

// his air, when it was read and changed since
air_save(id)
{
	new air = floatround(g_Air[id] * 10.0)
	if(g_AirSaved[id] < 0 || air == g_AirSaved[id] || !uni_db_ready())
		return

	new key[72],query[260]
	copy(key,71,g_DbKey[id])
	ARP_SqlEscape(key,71)
	if(ARP_SqlMode() == MYSQL)
		formatex(query,259,"REPLACE INTO %s (authid,air,updated) VALUES ('%s',%d,%d)",g_AirTable,key,air,get_systime())
	else
		formatex(query,259,"INSERT OR REPLACE INTO %s (authid,air,updated) VALUES ('%s',%d,%d)",g_AirTable,key,air,get_systime())

	g_AirSaved[id] = air
	ARP_CleverQuery(ARP_SqlHandle(),"UniDbSaved",query)
}

public UniDbSaved(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		uni_db_fail("write",error)

	return PLUGIN_CONTINUE
}

// ---------------------------------------------------------------------------------------------------------------------- ARP_H9Central (callfunc)

// what he wears, or has kept, for the central character's data; 1 when there is one
// The item of the uniform he wears, 0 for none (callfunc, ARP_Inventory: his window marks that item WORN)
public H9_UniformWornItem(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Worn[id])
		return 0

	return g_UItem[g_Worn[id] - 1]
}

// What he wears (callfunc, ARP_H9Carry: a uniform or a space suit lets him carry more): 0 nothing, 1 a faction's uniform, 2 a space suit, 3 clothes of his own
public H9_UniformWornKind(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_Worn[id])
		return 0

	new u = g_Worn[id] - 1

	return g_USpace[u] ? 2 : g_UCustom[u] ? 3 : 1
}

public H9Central_UniformGet(id,name[],namelen,model[],modellen)
{
	name[0] = 0
	model[0] = 0

	if(id < 1 || id > MAX_PLAYERS)
		return 0

	if(g_Worn[id])
	{
		copy(name,namelen,g_UName[g_Worn[id] - 1])
		copy(model,modellen,g_WornModel[id])
		return 1
	}

	if(g_PendName[id][0])
	{
		copy(name,namelen,g_PendName[id])
		copy(model,modellen,g_PendModel[id])
		return 1
	}

	return 0
}

// the central character has been loaded: its uniform replaces whatever the local table gave (an answer of it still on its way is ignored)
public H9Central_UniformLoad(id,const name[],const model[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_DbSeq[id]++

	if(g_Worn[id] && name[0] && equali(g_UName[g_Worn[id] - 1],name) && equali(g_WornModel[id],model))
		return 1

	uni_off(id)
	g_PendName[id][0] = 0
	g_PendModel[id][0] = 0

	if(name[0] && model[0])
		uni_keep(id,name,model)

	return 1
}

// msscript's character screen asks (charwindow.cpp): the player model of the uniform this player wears, or keeps to put on again
// once he is placed, so the figure of the character he plays wears it. The answer goes into msscript's cvar msscript_uniform_got:
// "" for none, and "" while arp_h9_uniforms is 0.
public CmdUniformOf()
{
	new arg[8],model[UNI_NAME]
	read_argv(1,arg,7)
	new id = str_to_num(arg)
	if(get_pcvar_num(p_On) && id >= 1 && id <= MAX_PLAYERS && is_user_connected(id))
	{
		if(g_Worn[id])
			copy(model,UNI_NAME - 1,g_WornModel[id])
		else if(g_PendModel[id][0])
			copy(model,UNI_NAME - 1,g_PendModel[id])
	}
	if(cvar_exists("msscript_uniform_got"))
		set_cvar_string("msscript_uniform_got",model)
	return PLUGIN_HANDLED
}

// ---------------------------------------------------------------------------------------------------------------------- the vacuum and the air

// this map has no air: a vacuum map (include\ApolloRP_H9Vacuum.inc), or arp_h9_vacuum_force 1 with arp_h9_spacesuit 1
bool:uni_airless()
	return get_pcvar_num(p_Space) && (get_pcvar_num(p_VacForce) || h9_vacuum_map(g_MapName))

// he wears a space suit (one kept to be put on again counts while it waits)
bool:vac_suited(id)
{
	if(g_Worn[id])
		return g_USpace[g_Worn[id] - 1] != 0

	new u = g_PendName[id][0] ? uni_by_name(g_PendName[id]) : -1

	return u >= 0 && g_USpace[u]
}

// THE AIR OF THE TWO SUITS. g_Air is one number, kept as it always was: percent of a Space Suit's full store, so old characters read as before. A softsuit holds only
// arp_h9_softsuit_store percent of that and uses it arp_h9_softsuit_use times as fast. Changing suits never makes air: a softsuit shows its own store's share. What a
// softsuit cannot hold stays while he only wears it, and is let out with the first breath from it.

// the suit he wears, or has kept to be put on again; -1: none
air_suit(id)
{
	new u = g_Worn[id] ? g_Worn[id] - 1 : g_PendName[id][0] ? uni_by_name(g_PendName[id]) : -1

	return u >= 0 && g_USpace[u] ? u : -1
}

// what a suit holds, in percent of a Space Suit's full store
Float:air_hold(u)
	return u >= 0 && g_USoft[u] ? float(clamp(get_pcvar_num(p_SoftStore),1,100)) : 100.0

// what a suit uses a second, in the same percent: arp_h9_oxygen_minutes is how long a full Space Suit lasts
Float:air_rate(u)
	return (u >= 0 && g_USoft[u] ? floatclamp(get_pcvar_float(p_SoftUse),0.1,10.0) : 1.0) * 100.0 / (floatmax(get_pcvar_float(p_OxyMinutes),0.1) * 60.0)

// how full the store of his suit is, 0 to 100 (without a suit: of a Space Suit's)
Float:air_shown(id)
{
	new Float:hold = air_hold(air_suit(id))

	return floatmin(g_Air[id],hold) * 100.0 / hold
}

// the time his air lasts where there is none, "7:30 left"
air_left(id,out[],len)
{
	new u = air_suit(id),secs = floatround(floatmin(g_Air[id],air_hold(u)) / air_rate(u),floatround_ceil)

	formatex(out,len,"%d:%02d left",secs / 60,secs % 60)
}

// what a softsuit is, from the cvars as they stand
soft_say(id)
{
	new Float:mins = get_pcvar_float(p_OxyMinutes) * air_hold(g_Softed) / 100.0 / floatclamp(get_pcvar_float(p_SoftUse),0.1,10.0)
	client_print(id,print_chat,"[ARP] Softsuit: cheap, holds %d%% of a space suit's air and uses it %.1f times as fast: a full one lasts %.1f minutes.",floatround(air_hold(g_Softed)),
		floatclamp(get_pcvar_float(p_SoftUse),0.1,10.0),mins)
}

// once a second, on an airless map, for a living player: his suit's air goes, and without a suit or air he chokes
vac_player(id,Float:now,bool:air)
{
	if(!is_user_alive(id) || !ARP_PlayerReady(id))
	{
		vac_quiet(id)
		g_VacSaid[id] = false
		g_VacNext[id] = now + 1.0
		return
	}

	// the hook: air where he stands (a pressurised room)
	if(air)
	{
		vac_quiet(id)
		g_VacNext[id] = now + 1.0
		return
	}

	// inside a mech he pilots (ARP_H9Mech): as good as a suit, and his own air is not used
	if(vac_mech(id))
	{
		vac_quiet(id)
		g_VacSaid[id] = false
		g_VacNext[id] = now + 1.0
		return
	}

	if(vac_suited(id))
	{
		if(!get_pcvar_num(p_Oxygen) || !g_Worn[id])
		{
			vac_quiet(id)
			return
		}

		new u = g_Worn[id] - 1
		g_Air[id] = floatmax(floatmin(g_Air[id],air_hold(u)) - air_rate(u),0.0)
		if(g_Air[id] > 0.0)
		{
			// a space suit is warned at 10 percent; a softsuit, whose 10 percent is under a minute, at 2 minutes and at 1 minute
			new Float:secs = g_Air[id] / air_rate(u),level
			if(g_USoft[u])
				level = secs <= 60.0 ? 2 : secs <= 120.0 ? 1 : 0
			else
				level = air_shown(id) <= 10.0 ? 1 : 0
			if(level > g_AirLow[id])
			{
				new left[16]
				air_left(id,left,charsmax(left))
				client_print(id,print_chat,"[ARP] Your suit's air is low (%d%%, %s). Get to air or use an oxygen tank.",floatround(air_shown(id),floatround_ceil),left)
				g_AirLow[id] = level
			}
			vac_quiet(id)
			g_VacSaid[id] = false
			return
		}
	}

	if(now < g_VacNext[id])
		return

	g_VacNext[id] = now + floatmax(get_pcvar_float(p_VacEvery),1.0)

	if(!g_VacSaid[id])
	{
		g_VacSaid[id] = true
		client_print(id,print_chat,vac_suited(id) ? "[ARP] Your suit has no air left: you are choking. Use an oxygen tank." : "[ARP] There is no air here: you are choking. Put on a space suit.")
	}

	vac_hurt(id)
}

// his gasp stops: breathe2.wav loops until it is stopped (the client's own breathing, of the melee bar, plays it the same way)
vac_quiet(id)
{
	if(!g_Gasping[id])
		return
	g_Gasping[id] = false
	if(g_VacSnd && is_user_connected(id))
		emit_sound(id,CHAN_VOICE,g_SndGasp,0.0,ATTN_NORM,SND_STOP,PITCH_NORM)
}

// the hook ARP_H9_VacuumAir: whether there is air where he stands (a pressurised room, a ship: ARP_H9Air)
bool:vac_air(id)
{
	new ret
	return g_VacFwd > 0 && ExecuteForward(g_VacFwd,ret,id) && ret == PLUGIN_HANDLED
}

// once a second: whether he has the low gravity. Leaving it, the normal gravity comes back at once, unless the game set its own meanwhile.
vac_gravity(id,bool:out)
{
	new bool:low = out && g_LowGrav < 1.0 && is_user_alive(id) && !vac_mech(id)
	if(g_LowG[id] && !low && is_user_alive(id))
	{
		new Float:g
		pev(id,pev_gravity,g)
		if(g == g_LowGrav)
			set_pev(id,pev_gravity,1.0)
	}
	g_LowG[id] = low
}

// every frame, before his movement and after it (the game sets 1 back on the ground in between, and what is left after it is what his game predicts with)
public VacThink(id)
{
	if(id < 1 || id > MAX_PLAYERS || !g_LowG[id])
		return FMRES_IGNORED

	new Float:g
	pev(id,pev_gravity,g)
	if(g <= 0.0 || g > g_LowGrav)
		set_pev(id,pev_gravity,g_LowGrav)

	return FMRES_IGNORED
}

// whether he pilots a mech (ARP_H9Mech's H9Mech_Piloting, as ARP_H9Ships and ARP_H9Gate ask it; false without that plugin running)
bool:vac_mech(id)
{
	new plugin = is_plugin_loaded("ARP_H9Mech.amxx",true),t[2],status[16]
	if(plugin < 0)
		return false
	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
	if(!equal(status,"running") && !equal(status,"debug"))
		return false
	if(callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") != 1)
		return false
	callfunc_push_int(id)

	return callfunc_end() == 1
}

// the vacuum's damage, as starvation's (ARP_HungerMod): the game's own, from within, as drowning is: no armour or shielding stops it, and nobody has a kill of it
vac_hurt(id)
{
	new Float:takes,Float:damage = get_pcvar_float(p_VacDamage)
	pev(id,pev_takedamage,takes)
	if(damage < 1.0 || takes == 0.0 || pev(id,pev_flags) & FL_GODMODE)
		return

	if(!pev_valid(g_VacEnt))
	{
		g_VacEnt = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
		if(!pev_valid(g_VacEnt))
			return
		set_pev(g_VacEnt,pev_classname,"vacuum")
	}

	new Float:origin[3]
	pev(id,pev_origin,origin)
	engfunc(EngFunc_SetOrigin,g_VacEnt,origin)

	if(g_VacSnd && get_pcvar_num(p_VacSounds))
	{
		// one gasp and one grunt for both: a man's are pitched down (breathe2.wav alone sounds a woman's), a woman's up (the grunts are a man's)
		new bool:woman = uni_sex(id) != 0
		if(!g_Gasping[id])
			emit_sound(id,CHAN_VOICE,g_SndGasp,1.0,ATTN_NORM,0,woman ? random_num(100,108) : random_num(72,80))
		g_Gasping[id] = true
		emit_sound(id,CHAN_BODY,g_SndPain[random_num(0,sizeof(g_SndPain) - 1)],0.8,ATTN_NORM,0,woman ? random_num(118,126) : random_num(94,102))
	}

	if(is_plugin_loaded("ARP_H9Central.amxx",true) >= 0 && callfunc_begin("H9Central_DeathBy","ARP_H9Central.amxx") == 1)
	{
		callfunc_push_int(id)
		callfunc_push_str("Choked in the vacuum",false)
		callfunc_end()
	}

	ExecuteHamB(Ham_TakeDamage,id,g_VacEnt,g_VacEnt,damage,DMG_DROWN)
}

// the Oxygen Tank: fills his suit's air by arp_h9_oxygen_fill percent
public _OxygenTank(id,ItemId)
{
	if(!get_pcvar_num(p_Space) || !get_pcvar_num(p_Oxygen))
	{
		client_print(id,print_chat,"[ARP] A tank of air for a space suit. Space suits need no air on this server.")
		return PLUGIN_HANDLED
	}
	if(g_AirSaved[id] < 0)
	{
		client_print(id,print_chat,"[ARP] Your suit's air is not known yet. Try again in a moment.")
		return PLUGIN_HANDLED
	}
	new Float:hold = air_hold(air_suit(id))
	if(g_Air[id] >= hold - 0.05)
	{
		client_print(id,print_chat,"[ARP] Your suit's air is full.")
		return PLUGIN_HANDLED
	}
	if(ARP_GetUserItemNum(id,ItemId) < 1)
		return PLUGIN_HANDLED

	ARP_SetUserItemNum(id,ItemId,ARP_GetUserItemNum(id,ItemId) - 1)
	// arp_h9_oxygen_fill is a percent of the store that is filled, his softsuit's or a Space Suit's
	g_Air[id] = floatmin(g_Air[id] + float(clamp(get_pcvar_num(p_OxyFill),1,100)) * hold / 100.0,hold)
	g_AirLow[id] = 0
	g_VacSaid[id] = false
	if(g_TankSnd && is_user_alive(id))
		emit_sound(id,CHAN_ITEM,g_SndTank,0.7,ATTN_NORM,0,random_num(105,115))
	client_print(id,print_chat,"[ARP] You fill your suit's air: %d%%.",floatround(air_shown(id),floatround_ceil))

	return PLUGIN_HANDLED
}

// ARP_H9Ships (callfunc): the Dock Master's items: 0 the first space suit, 1 the Oxygen Tank (0 while arp_h9_oxygen is 0), 2 the first softsuit; 0 for none
public H9_SpaceItem(which)
{
	if(which == 1)
		return get_pcvar_num(p_Oxygen) ? g_Tank : 0
	if(which == 2)
		return g_Softed >= 0 ? g_UItem[g_Softed] : 0

	return g_Spaced >= 0 ? g_UItem[g_Spaced] : 0
}

public CmdOxygen(id)
{
	if(!is_user_connected(id))
		return PLUGIN_HANDLED

	g_AirOff[id] = !g_AirOff[id]
	if(g_AirSaved[id] < 0)
		client_print(id,print_chat,"[ARP] Your suit's air is not known yet. The OXYGEN panel is %s.",g_AirOff[id] ? "hidden" : "shown")
	else if(get_pcvar_num(p_Oxygen))
		client_print(id,print_chat,"[ARP] Your suit's air: %d%%. The OXYGEN panel is %s (arp_oxygen or say /oxygen again to %s it).",floatround(air_shown(id),floatround_ceil),
			g_AirOff[id] ? "hidden" : "shown",g_AirOff[id] ? "show" : "hide")
	else
		client_print(id,print_chat,"[ARP] The OXYGEN panel is %s (arp_oxygen or say /oxygen again to %s it).",g_AirOff[id] ? "hidden" : "shown",g_AirOff[id] ? "show" : "hide")

	return PLUGIN_HANDLED
}

// the server's console: the space suit a look gets, "arp_h9_spacesuit_for <model> [male|female]" (no gender: the look's own)
public CmdSuitFor()
{
	new look[UNI_NAME],g[8],suit[UNI_NAME]
	read_argv(1,look,UNI_NAME - 1)
	read_argv(2,g,7)
	if(!look[0] || g_Spaced < 0)
	{
		server_print("[ARP] arp_h9_spacesuit_for <model> [male|female]: the space suit that look wears.%s",g_Spaced < 0 ? " No space suit is in uniforms.ini." : "")
		return PLUGIN_HANDLED
	}

	new female = g[0] ? (equali(g,"female") ? 1 : 0) : (containi(look,"fem") != -1 ? 1 : 0)
	new sex = female ? (containi(look,"bfem") != -1 ? 2 : 1) : 0
	new bool:made = uni_space_for(g_Spaced,look,sex,suit,UNI_NAME - 1)
	server_print("[ARP] %s (%s): %s%s",look,sex == 2 ? "blond woman" : sex ? "woman" : "man",suit,made ? "" : " (none made for that look: the nearest by gender)")
	if(g_Softed >= 0)
	{
		uni_space_for(g_Softed,look,sex,suit,UNI_NAME - 1)
		server_print("[ARP] %s: softsuit %s (holds %d%% of the Space Suit's air, uses it %.1f times as fast)",look,suit,floatround(air_hold(g_Softed)),get_pcvar_float(p_SoftUse))
	}

	return PLUGIN_HANDLED
}

// the server's console: whether this map is airless, and why, and each player's suit and air
public CmdVacuum()
{
	new prefix[64],name[32]
	get_pcvar_string(p_VacPrefix,prefix,charsmax(prefix))
	server_print("[ARP] vacuum: %s is %s (arp_h9_spacesuit %d, prefix ^"%s^", space_maps.ini %s, arp_h9_vacuum_force %d); damage %d every %d s, sounds %d (%s); oxygen %d, %d minutes, a tank %d%%; gravity out of the air %.3f.",
		g_MapName,uni_airless() ? "AIRLESS" : "not airless",get_pcvar_num(p_Space),prefix,h9_vacuum_listed(g_MapName) ? "lists it" : "does not list it",get_pcvar_num(p_VacForce),get_pcvar_num(p_VacDamage),
		get_pcvar_num(p_VacEvery),get_pcvar_num(p_VacSounds),g_VacSnd ? "precached" : "not precached",get_pcvar_num(p_Oxygen),get_pcvar_num(p_OxyMinutes),get_pcvar_num(p_OxyFill),g_LowGrav)

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue
		get_user_name(id,name,charsmax(name))
		new Float:g
		pev(id,pev_gravity,g)
		server_print("  %s: %s, air %.1f%% of a space suit's%s, gender %d, sex %d, gravity %.3f%s%s",name,vac_suited(id) ? g_WornModel[id] : "no suit",g_Air[id],g_AirSaved[id] < 0 ? " (not read)" : "",g_Gender[id],
			uni_sex(id),g,g_LowG[id] ? " (low: out of the air)" : "",is_user_bot(id) ? ", a bot (does not choke)" : "")
	}

	return PLUGIN_HANDLED
}
