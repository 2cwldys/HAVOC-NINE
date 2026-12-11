#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <hamsandwich>
#include <ApolloRP>
#include <ApolloRP_Chat>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Uniform>
#include <ApolloRP_H9Cover>
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <ApolloRP_H9Cfg>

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
	new path[64]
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
	}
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
	else if(!g_UCustom[u] && (g_UFaction[u] < ARP_H9_TEAM_FIRST || g_UFaction[u] > ARP_H9_TEAMS))
		copy(why,63,"no faction (msr, ins or pro)")
	else if(!g_UCustom[u] && !g_USrc[u][0])
		copy(why,63,"no models")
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

	// custom clothing is no disguise
	if(g_UCustom[u])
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

	return g_UMCount[u]
}

uni_base_name(u,base,out[],len)
	copy(out,min(len,g_UBLen[u][base]),g_UModel[u][g_UBFirst[u][base]])

uni_var_label(u,v,out[],len)
	copy(out,len,v ? g_UVarLab[u][v - 1] : g_UClean[u])

uni_base_size(u,base)
{
	new n
	for(new m;m < g_UMCount[u];m++)
		if(g_UMBase[u][m] == base)
			n++

	return n
}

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
	if(g_UCustom[u])
		return true

	if(team < ARP_H9_TEAM_FIRST || team > ARP_H9_TEAMS)
		return false

	if(team == g_UFaction[u])
		return true

	return g_UAnyone[u] && get_pcvar_num(p_Disguise)
}

// whether he may put the uniform on now; say: tell him why not
bool:uni_can_use(id,u,bool:say)
{
	if(!is_user_connected(id) || is_user_bot(id))
		return false

	if(!get_pcvar_num(p_On))
	{
		if(say)
			client_print(id,print_chat,"[ARP] Uniforms are switched off on this server.")
		return false
	}

	if(g_UCustom[u] && !get_pcvar_num(p_Custom))
	{
		if(say)
			client_print(id,print_chat,"[ARP] Custom clothing is switched off on this server.")
		return false
	}

	if(!g_HaveForce || !ARP_H9_UniformRule())
	{
		if(say)
			client_print(id,print_chat,"[ARP] Uniforms can be worn only while the faction models are in force (arp_h9_forcemodel 1).")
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

	new u
	while(u < g_UNum && (g_UFaction[u] != team || g_UAnyone[u] || !g_UItem[u]))
		u++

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

	if(uni_can_use(id,u,true))
		uni_base_menu(id,u)

	return PLUGIN_HANDLED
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

	// one base: straight to its variants
	if(g_UBCount[u] == 1)
	{
		uni_variant_menu(id,u,0)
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
		uni_base_name(u,b,base,UNI_NAME - 1)
		n = uni_base_size(u,b)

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

	new only = -1,n
	for(new m;m < g_UMCount[u];m++)
		if(g_UMBase[u][m] == b)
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

	new base[UNI_NAME],title[64],label[UNI_VAR],text[64],info[8]
	uni_base_name(u,b,base,UNI_NAME - 1)
	formatex(title,63,"%s: pick a variant",base)

	new menu = menu_create(title,"UniVariantHandle")

	// in the order of the variants line, the base itself (Clean) first
	for(new v;v <= g_UVarNum[u];v++)
		for(new m;m < g_UMCount[u];m++)
		{
			if(g_UMBase[u][m] != b || g_UMVar[u][m] != v)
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
	else if(uni_parse(u) > 1)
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
		ARP_AddHudItem(id,HUD_PRIM,0,"Uniform: %s%s",g_UName[g_Worn[id] - 1],uni_hidden(id) ? " (disguised)" : "")

	return PLUGIN_CONTINUE
}

// the item menu's Description of a uniform he wears says so
public EventDescription(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0],u = uni_by_item(Data[1])
	if(u < 0 || id < 1 || id > MAX_PLAYERS || g_Worn[id] != u + 1)
		return PLUGIN_CONTINUE

	client_print(id,print_chat,"[ARP] %s",g_UDesc[u])
	client_print(id,print_chat,"[ARP] You are wearing it: %s.",g_WornModel[id])

	return PLUGIN_HANDLED
}

// once a second: a worn uniform that may no longer be worn comes off; a kept one is put on again when it may be
public uni_tick()
{
	new Float:now = get_gametime(),bool:adventure = get_cvar_num("arp_h9_adventure_on") > 0

	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id) || is_user_bot(id))
			continue

		if(g_Worn[id])
		{
			new u = g_Worn[id] - 1,team = uni_team(id)

			if(!get_pcvar_num(p_On) || !g_HaveForce || !ARP_H9_UniformRule())
			{
				uni_off(id)
				client_print(id,print_chat,"[ARP] Uniforms are off now: you take off the %s.",g_UName[u])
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

			continue
		}

		// an adventure map has no teams to be put on: his character's faction is enough
		if(!g_Placed[id] && adventure && uni_team(id) > 0)
			g_Placed[id] = true

		if(!g_PendName[id][0] || !g_Placed[id] || !ARP_PlayerReady(id) || !is_user_alive(id) || !uni_rule())
			continue

		new u = uni_by_name(g_PendName[id])
		if(u < 0)
		{
			log_amx("[ARP] uniforms: a kept uniform, ^"%s^", is not on this server: let go.",g_PendName[id])
			g_PendName[id][0] = 0
			continue
		}

		new m,why[64]
		if(g_UCustom[u])
			m = uni_custom_ok(g_PendModel[id],why,63) ? 0 : -1
		else
			m = uni_model_index(u,g_PendModel[id])

		if(m >= 0 && uni_can_use(id,u,false))
		{
			if(g_UCustom[u])
				uni_wear_custom(id,u,g_PendModel[id],true)
			else
				uni_wear(id,u,m,true)
			continue
		}

		if(now - g_PendSince[id] < UNI_GRACE)
			continue

		if(m < 0)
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
