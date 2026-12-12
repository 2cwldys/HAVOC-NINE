#include <amxmodx>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Teams>

// fmod_list holds a faction's whole list three times
#pragma dynamic 16384

// H9: ARP_ForceModel -- each faction's players wear a model of that faction's list (docs\ARP_SIEGE.txt, 8), and get their own model back when the force no longer needs to
// replace it.
//
// THE LISTS: arp_h9_models_msr, arp_h9_models_ins and arp_h9_models_pro, model names (the folders of models\player) split by ";". The Middle Sea Republic's and the
// Insurrection's defaults are every side model of the match modes' classes (ts_matchmode.cfg tsm_class1 to 8, each with all its variants, the Mech and the droids left
// out), the Insurrection's with its other installed ins_ and XCCPsgts models; the Proletarians' are the proletarian models the roaming citizens wear. A name that is not
// installed is left out of a list (the log says so once). Any model of his faction's list is the player's to wear: only a model outside it is replaced.
//
// THE RULE, while arp_h9_forcemodel is 1 and Apollo RP's team play runs (arp_teamplay_on): a player's faction is his team field (pev team, written by ARP_TS from his job).
// A model in his faction's list is kept, whatever he picks. Any other is replaced by the model of the list his character wore last (kept with it in the table
// arp_h9_faction, which is read after he comes in: the model the force picked meanwhile gives way to it), else his own model when that one is in the list, else by one
// of the list picked at random,
// and the model he had is remembered as his own. When he changes faction, the force is turned off, or team play stops, a model this plugin wrote is put back to his own
// model (or forced again from the new faction's list). A model he sets himself becomes his own model. Checked when his userinfo changes, when ARP_TS moves him
// (ARP_H9_TeamChanged) and once a second. TS writes no model on Apollo RP's teams (mp_teammodels_force 0), so nothing fights it. Bots are left to their own plugin:
// tsrp_roambots reads the same switch and lists for its citizens.
//
// Its cvars: arp_h9_forcemodel 0 (stock Apollo RP: models are the players' own; arp.cfg ships 1) and the three lists, all read live. While the force runs no player's look
// is what he types into the console's model command: the Proletarians are held to their list as the other factions are, and the one way to look otherwise is an item
// of the inventory (a uniform, or custom clothing: ARP_Uniforms).
//
// PLAIN CLOTHES, while arp_h9_uniforms_only is 1 (stock 0; arp.cfg ships 1) and arp_h9_uniforms is 1: a member of the Middle Sea Republic or the Insurrection who wears no
// uniform is dressed from the Proletarians' list, and on an adventure map in the adventure's own look. His faction's models come with the uniform alone, which his
// faction's recruiting office gives him. On a roleplay map with no office of his faction (ARP_NPCs, H9_Offices) he is dressed from his faction's list as before.
//
// A FACTION'S OWN MODEL. Where a member of a player-made faction is dressed as the Proletarians are, he wears the model its leader chose (ARP_H9Factions, H9Factions_Model)
// and no other, when there is one that this map has loaded. When there is none any more he has his own again, and then the Proletarians' rule.
//
// UNIFORMS (ARP_Uniforms, docs\ARP_UNIFORMS.txt; the natives are in include\ApolloRP_H9Uniform.inc): while the force runs, a uniform's
// model is the one the force keeps for its wearer, in place of his faction's list. The model he had before he put it on is remembered, and he gets it back when
// he takes it off (his faction's rule above when his list no longer holds it). A model he sets himself while he wears it is the one he gets back. When the rule
// stops holding, the uniform's model is treated as any model this plugin wrote (ARP_Uniforms takes the uniform off within a second).
// A SEALED uniform (a space suit: ARP_H9_UniformModelOn with always 1) is kept whatever the rule says: with the force off its model is still kept, and taking it off gives
// back the model he had.
//
// ADVENTURE MAPS (arp_h9_adventure, docs\ARP_SPACE_ADVENTURE_PLAN.txt): there is no team play there, so a player's faction is the one his character had on the last
// roleplay map, kept with the model he wore in the table arp_h9_faction (and in the central character's data). The Middle Sea Republic's and the Insurrection's players
// keep their faction's models there, the one they wore first of all; a Proletarian, or a character that was on no roleplay map yet, has the adventure's own look. The
// cvar arp_h9_wears tells msscript whose model is kept from here (one character for each slot, 1 or 0), and it leaves those alone.
//
// STAFF: a model a central admin gives a player (ARP_H9Central's arp_central_model, by callfunc H9Central_ModelSet) goes before all of the above: it is kept
// whatever his faction, his uniform and the switches are, until the admin takes it back. What the player chooses meanwhile is remembered as his own.

#define FMOD_TASK 73611
#define FMOD_LIST 2048
#define FMOD_MODELS 128
#define FMOD_NAME 32

new p_Force
new p_List[ARP_H9_TEAMS + 1]
new p_TeamsOn

new g_Own[MAX_PLAYERS + 1][FMOD_NAME]           // the player's own model: what he chose, put back when the force no longer replaces it
new g_Forced[MAX_PLAYERS + 1][FMOD_NAME]        // the model this plugin wrote for him, empty when none
new bool:g_Writing[MAX_PLAYERS + 1]             // this plugin is writing his model key now
new g_Uniform[MAX_PLAYERS + 1][FMOD_NAME]       // the model of the uniform he wears (ARP_Uniforms), empty when none
new g_Before[MAX_PLAYERS + 1][FMOD_NAME]        // the model he had before he put the uniform on
new bool:g_Sealed[MAX_PLAYERS + 1]              // the uniform he wears is kept whatever the force's rule (a space suit)
new g_Staff[MAX_PLAYERS + 1][FMOD_NAME]         // the model a central admin gave him, empty when none

new bool:g_Chosen[MAX_PLAYERS + 1]              // he wears the model that the leader of his player-made faction chose
new bool:g_Factions                             // ARP_H9Factions runs

new p_Adventure                                 // arp_h9_adventure_on (ARP_Core): an adventure map
new p_Only
new p_Uniforms                                  // arp_h9_uniforms (ARP_Uniforms)
new g_Offices = -1                              // the factions with a recruiting office on this map, a bit for each team; -1: not known yet
new g_OfficesIn                                 // checks until it is asked again
new p_Wears                                     // arp_h9_wears: whose model is kept from here, for msscript
new g_Faction[MAX_PLAYERS + 1]                  // his character's faction: his team on a roleplay map, the kept one on an adventure map; 0 for none
new g_FacModel[MAX_PLAYERS + 1][FMOD_NAME]      // the model of that faction he wore
new g_FacSaved[MAX_PLAYERS + 1][FMOD_NAME + 4]  // both, as the table has them
new g_FacKey[MAX_PLAYERS + 1][36]               // the character key they are kept under, empty until ARP has loaded him
new g_FacSeq[MAX_PLAYERS + 1]
new bool:g_FacMade

new g_From[ARP_H9_TEAMS + 1][FMOD_LIST]         // each list as it was last parsed
new g_Models[ARP_H9_TEAMS + 1][FMOD_MODELS][FMOD_NAME]
new g_Count[ARP_H9_TEAMS + 1]

public plugin_init()
{
	p_Force = register_cvar("arp_h9_forcemodel","0")
	p_List[ARP_H9_TEAM_MSR] = register_cvar("arp_h9_models_msr","repuheavy_pack;repuheavy_fem_pack;repuheavy_soot_blood;repuheavy_blooded;RepuHeavyGld;RepuHeavyGld_dust;RepuHeavyGld_soot;RepuHeavyGld_mud;RepuHeavyGld_blooded;RepuHeavyGld_stripped;RepuHeavyGld_sootbld;RepuHeavyGld_smashed;repughillie;repughillie_dust;repughillie_soot;repughillie_mud;repughillie_blooded;repughillie_stripped;repughillie_soot_blood;repughillie_smashed;HeavyTengu;RepuHeavyW;RepuHeavyW_dust;RepuHeavyW_soot;RepuHeavyW_mud;RepuHeavyW_blooded;RepuHeavyW_stripped;RepuHeavyW_soot_blood;RepuHeavyW_smashed;RepuHeavyM;RepuHeavyM_dust;RepuHeavyM_soot;RepuHeavyM_mud;RepuHeavyM_blooded;RepuHeavyM_stripped;RepuHeavyM_soot_blood;RepuHeavyM_smashed;RepuTengu;RepuTengu_dust;RepuTengu_soot;RepuTengu_mud;RepuTengu_blooded;RepuTengu_soot_blood;RepuTengu_smashed;RepuTengu_stripped;repuheavy_recon;reputengu_dust;reputengu_soot;reputengu_mud;reputengu_blooded;reputengu_soot_blood;reputengu_smashed;reputengu_stripped;RepuTenguCH;RepuTenguG;RepuTenguMR;RepuTenguO;RepuTenguP;RepuTenguR;RepuTenguW;RepuTenguW2;RepuTenguY")
	p_List[ARP_H9_TEAM_INSURRECTION] = register_cvar("arp_h9_models_ins","XCCPSoldier-wartorn;XCCPmutant;XCCPsgts_helmet_off;ins_proletarian;ins_prole_helm;XCCPsgts;XCCPsgg;ins_medic_belt;ins_medic_fem;XCCPRurik;XCCPRurik_battle-worn;XCCPRurik_scuffed;XCCPRurik_wrecked;ins_prole_fem;ins_prole_bfem;ins_medic;ins_medic_bfem;XCCPsgts_arctic;XCCPsgts_desert;XCCPsgts_mask_only;XCCPsgts_woodland;XCCPsgts_wrecked")
	p_List[ARP_H9_TEAM_PROLETARIAN] = register_cvar("arp_h9_models_pro","proletarian;proletarian_healthy;proletarian_dirty;prole_fem;prole_bfem")
	p_Only = register_cvar("arp_h9_uniforms_only","0")
	p_Wears = register_cvar("arp_h9_wears","",FCVAR_SPONLY)

	register_forward(FM_ClientUserInfoChanged,"fmod_UserInfo",1)
	set_task(1.0,"fmod_Tick",FMOD_TASK,_,_,"b")
}

public plugin_natives()
{
	register_library("arp_forcemodel")
	register_native("ARP_H9_UniformRule","_UniformRule")
	register_native("ARP_H9_UniformTeam","_UniformTeam")
	register_native("ARP_H9_UniformModelOn","_UniformModelOn")
	register_native("ARP_H9_UniformModelOff","_UniformModelOff")
	register_native("ARP_H9_UniformBefore","_UniformBefore")
}

// The core runs this from its plugin_precache, before this plugin's plugin_init.
public ARP_Init()
{
	ARP_RegisterPlugin("ForceModel",ARP_VERSION,"H9","Each faction's players wear a model of its list, and get their own back")
	ARP_RegisterEvent("Player_Ready","fac_Ready")
	ARP_RegisterEvent("Player_Save","fac_Save")
}

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(FMOD_TASK)
	pause("d")
}

public client_putinserver(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	get_user_info(id,"model",g_Own[id],FMOD_NAME - 1)
	g_Faction[id] = 0
	g_FacModel[id][0] = 0
	g_FacSaved[id][0] = 0
	g_FacKey[id][0] = 0
	g_FacSeq[id]++
	g_Staff[id][0] = 0
	g_Forced[id][0] = 0
	g_Chosen[id] = false
	g_Writing[id] = false
	g_Uniform[id][0] = 0
	g_Before[id][0] = 0
	g_Sealed[id] = false
}

public client_disconnected(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_Own[id][0] = 0
	g_Forced[id][0] = 0
	g_Writing[id] = false
	g_Uniform[id][0] = 0
	g_Before[id][0] = 0
	g_Sealed[id] = false
}

// ARP_TS has put a player on the team of his job
public ARP_H9_TeamChanged(id,oldteam,newteam)
{
	#pragma unused oldteam,newteam

	if(id >= 1 && id <= MAX_PLAYERS && is_user_connected(id))
		fmod_apply(id)
}

// a model key that is not the one this plugin wrote is the player's own choice
public fmod_UserInfo(id,buffer)
{
	if(id < 1 || id > MAX_PLAYERS || g_Writing[id] || !is_user_connected(id) || is_user_bot(id))
		return FMRES_IGNORED

	new live[FMOD_NAME]
	get_user_info(id,"model",live,FMOD_NAME - 1)

	if(!g_Forced[id][0] || !equali(live,g_Forced[id]))
	{
		copy(g_Own[id],FMOD_NAME - 1,live)
		g_Forced[id][0] = 0

		// set while he wears a uniform: the model he gets back when he takes it off
		if(g_Uniform[id][0])
			copy(g_Before[id],FMOD_NAME - 1,live)
	}

	fmod_apply(id)

	return FMRES_IGNORED
}

public fmod_Tick()
{
	new wears[MAX_PLAYERS + 1],old[MAX_PLAYERS + 1],bool:adventure = fmod_adventure(),last = min(get_maxplayers(),MAX_PLAYERS)

	if(--g_OfficesIn < 0)
	{
		g_OfficesIn = 5
		g_Offices = fmod_offices()
		g_Factions = fmod_runs("ARP_H9Factions.amxx")
	}

	for(new id = 1;id <= last;id++)
	{
		if(is_user_connected(id))
			fmod_apply(id)

		wears[id - 1] = adventure && is_user_connected(id) && !is_user_bot(id) && fmod_keeps(id) ? '1' : '0'
	}

	get_pcvar_string(p_Wears,old,MAX_PLAYERS)
	if(adventure && !equal(old,wears))
		set_pcvar_string(p_Wears,wears)
}

// an adventure map that Apollo RP runs on
bool:fmod_adventure()
{
	if(!p_Adventure)
		p_Adventure = get_cvar_pointer("arp_h9_adventure_on")

	return p_Adventure && get_pcvar_num(p_Adventure) > 0
}

// his faction: the team field on a roleplay map, the kept one on an adventure map. The members of player-made factions dress as the Proletarians do.
fmod_team(id)
{
	if(fmod_adventure())
		return g_Faction[id]

	new team = pev(id,pev_team)

	return team == ARP_H9_TEAM_FACTIONS ? ARP_H9_TEAM_PROLETARIAN : team
}

fmod_offices()
{
	if(is_plugin_loaded("ARP_NPCs.amxx",true) == INVALID_PLUGIN_ID || callfunc_begin("H9_Offices","ARP_NPCs.amxx") != 1)
		return 0

	return callfunc_end()
}

// a plugin that is in the list and runs: a call into one that did not load would end the caller's function
bool:fmod_runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return equal(status,"running") || equal(status,"debug")
}

// the model the leader of his player-made faction chose, while he stands with that faction on a roleplay map; false: none
bool:fmod_faction(id,model[FMOD_NAME])
{
	model[0] = 0
	if(!g_Factions || fmod_adventure() || pev(id,pev_team) != ARP_H9_TEAM_FACTIONS)
		return false

	new num = ARP_H9_FactionOf(id)
	if(num < 1 || callfunc_begin("H9Factions_Model","ARP_H9Factions.amxx") != 1)
		return false

	callfunc_push_int(num)
	callfunc_push_array(model,FMOD_NAME,true)
	callfunc_push_int(FMOD_NAME - 1)

	return callfunc_end() == 1
}

// the faction whose list dresses a member of this one
fmod_dress(team)
{
	if((team != ARP_H9_TEAM_MSR && team != ARP_H9_TEAM_INSURRECTION) || !get_pcvar_num(p_Only))
		return team

	if(!p_Uniforms)
		p_Uniforms = get_cvar_pointer("arp_h9_uniforms")

	return p_Uniforms && get_pcvar_num(p_Uniforms) && (fmod_adventure() || g_Offices & (1<<team)) ? ARP_H9_TEAM_PROLETARIAN : team
}

// whether the faction's list rules his model
bool:fmod_listed(team)
	return fmod_on() && team >= ARP_H9_TEAM_FIRST && team <= ARP_H9_TEAMS && fmod_list(team) && !(team == ARP_H9_TEAM_PROLETARIAN && fmod_adventure())

// whether his model is this plugin's to keep: an admin's, a uniform's or his faction's
bool:fmod_keeps(id)
	return g_Staff[id][0] || fmod_worn(id) || fmod_listed(fmod_dress(fmod_team(id)))

bool:fmod_on()
{
	if(!get_pcvar_num(p_Force))
		return false

	if(fmod_adventure())
		return true

	if(!p_TeamsOn)
		p_TeamsOn = get_cvar_pointer("arp_teamplay_on")

	return p_TeamsOn && get_pcvar_num(p_TeamsOn) > 0
}

// a uniform may be worn: the force runs
bool:fmod_uniform_rule()
	return fmod_on()

// the uniform he wears is kept now: a sealed one always, any other while the force runs
bool:fmod_worn(id)
	return g_Uniform[id][0] && (g_Sealed[id] || fmod_uniform_rule())

forward bool:fmod_in(team,const model[])
forward bool:fmod_on()
forward bool:fmod_uniform_rule()
forward bool:fmod_worn(id)

// a faction's list, parsed again only when its cvar changed; returns how many models it holds
fmod_list(team)
{
	new now[FMOD_LIST]
	get_pcvar_string(p_List[team],now,FMOD_LIST - 1)

	if(equal(now,g_From[team]))
		return g_Count[team]

	copy(g_From[team],FMOD_LIST - 1,now)
	g_Count[team] = 0

	new piece[FMOD_NAME],rest[FMOD_LIST],carry[FMOD_LIST],path[96]
	copy(rest,FMOD_LIST - 1,now)

	while(rest[0] && g_Count[team] < FMOD_MODELS)
	{
		strtok(rest,piece,FMOD_NAME - 1,carry,FMOD_LIST - 1,';',1)
		copy(rest,FMOD_LIST - 1,carry)
		trim(piece)

		if(!piece[0])
			continue

		formatex(path,95,"models/player/%s/%s.mdl",piece,piece)
		if(!file_exists(path))
		{
			log_amx("[ARP] forced models: %s is not installed (%s): left out of the list.",piece,path)
			continue
		}

		if(fmod_in(team,piece))
			continue

		copy(g_Models[team][g_Count[team]++],FMOD_NAME - 1,piece)
	}

	return g_Count[team]
}

bool:fmod_in(team,const model[])
{
	for(new i;i < g_Count[team];i++)
		if(equali(model,g_Models[team][i]))
			return true

	return false
}

fmod_write(id,const model[])
{
	g_Writing[id] = true
	engfunc(EngFunc_SetClientKeyValue,id,engfunc(EngFunc_GetInfoKeyBuffer,id),"model",model)
	g_Writing[id] = false
}

fmod_apply(id)
{
	if(is_user_bot(id))
		return

	new live[FMOD_NAME],team = fmod_team(id)
	get_user_info(id,"model",live,FMOD_NAME - 1)

	// his character's faction, whatever he wears: it goes with him to an adventure map
	if(team >= ARP_H9_TEAM_FIRST && team <= ARP_H9_TEAMS)
		g_Faction[id] = team

	// a central admin's: before everything else
	if(g_Staff[id][0])
	{
		copy(g_Forced[id],FMOD_NAME - 1,g_Staff[id])
		if(!equali(live,g_Staff[id]))
			fmod_write(id,g_Staff[id])

		return
	}

	// a uniform: its model is kept while the rule holds (a sealed one always)
	if(fmod_worn(id))
	{
		copy(g_Forced[id],FMOD_NAME - 1,g_Uniform[id])
		if(!equali(live,g_Uniform[id]))
			fmod_write(id,g_Uniform[id])

		return
	}

	team = fmod_dress(team)

	// the model of his player-made faction, where the Proletarians' list would dress him
	new chosen[FMOD_NAME]
	if(fmod_listed(team) && fmod_faction(id,chosen))
	{
		g_Chosen[id] = true
		if(equali(live,chosen))
			return

		if(!g_Forced[id][0] || !equali(live,g_Forced[id]))
			copy(g_Own[id],FMOD_NAME - 1,live)

		copy(g_Forced[id],FMOD_NAME - 1,chosen)
		fmod_write(id,chosen)

		return
	}

	// no longer: his own model, and then the rule below
	if(g_Chosen[id])
	{
		g_Chosen[id] = false
		if(g_Forced[id][0] && g_Own[id][0] && equali(live,g_Forced[id]))
		{
			g_Forced[id][0] = 0
			copy(live,FMOD_NAME - 1,g_Own[id])
			fmod_write(id,live)
		}
	}

	if(!fmod_listed(team))
	{
		// no force: a model this plugin wrote goes back to his own
		if(g_Forced[id][0])
		{
			if(equali(live,g_Forced[id]) && g_Own[id][0])
				fmod_write(id,g_Own[id])

			g_Forced[id][0] = 0
		}

		return
	}

	if(fmod_in(team,live))
	{
		// what goes with him to an adventure map
		if(team == g_Faction[id])
			copy(g_FacModel[id],FMOD_NAME - 1,live)
		return
	}

	// not his faction's: the one his character wore last (kept with it, arp_h9_faction), his own model when the list has it, else one of the list
	if(!g_Forced[id][0] || !equali(live,g_Forced[id]))
		copy(g_Own[id],FMOD_NAME - 1,live)

	new pick[FMOD_NAME]
	if(team == g_Faction[id] && g_FacModel[id][0] && fmod_in(team,g_FacModel[id]))
		copy(pick,FMOD_NAME - 1,g_FacModel[id])
	else if(g_Own[id][0] && fmod_in(team,g_Own[id]))
		copy(pick,FMOD_NAME - 1,g_Own[id])
	else
		copy(pick,FMOD_NAME - 1,g_Models[team][random_num(0,g_Count[team] - 1)])

	copy(g_Forced[id],FMOD_NAME - 1,pick)
	fmod_write(id,pick)
}

// ---------------------------------------------------------------------------------------------------------------------- the faction that goes to an adventure map

// ARP has loaded the character: his row is asked for
public fac_Ready(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(id < 1 || id > MAX_PLAYERS || is_user_bot(id) || ARP_SqlHandle() == Empty_Handle)
		return PLUGIN_CONTINUE

	// the character key; none for an authid ARP saves no character under
	new authid[36],key[72],query[200],data[3]
	get_user_authid(id,authid,35)
	ARP_GetUserKey(id,g_FacKey[id],35)
	if(equal(g_FacKey[id],authid) && (containi(authid,"PENDING") != -1 || containi(authid,"LAN") != -1 || equali(authid,"STEAM_0:0") || containi(authid,"UNKNOWN") != -1))
		g_FacKey[id][0] = 0

	if(!g_FacKey[id][0])
		return PLUGIN_CONTINUE

	if(!g_FacMade)
	{
		g_FacMade = true
		ARP_CleverQuery(ARP_SqlHandle(),"fac_Done","CREATE TABLE IF NOT EXISTS arp_h9_faction (authid VARCHAR(36) NOT NULL PRIMARY KEY,faction INT(11),model VARCHAR(64),updated INT(11))")
	}

	copy(key,71,g_FacKey[id])
	ARP_SqlEscape(key,71)
	formatex(query,199,"SELECT faction,model FROM arp_h9_faction WHERE authid='%s'",key)
	data[0] = id
	data[1] = get_user_userid(id)
	data[2] = ++g_FacSeq[id]
	ARP_CleverQuery(ARP_SqlHandle(),"fac_Loaded",query,data,3)

	return PLUGIN_CONTINUE
}

public fac_Loaded(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused size,queuetime

	new id = data[0]
	if(failstate != TQUERY_SUCCESS || errnum)
	{
		log_amx("[ARP] forced models: a character's faction could not be read (%s).",error)
		return PLUGIN_CONTINUE
	}

	if(!is_user_connected(id) || get_user_userid(id) != data[1] || g_FacSeq[id] != data[2] || SQL_NumResults(query) < 1)
		return PLUGIN_CONTINUE

	new model[FMOD_NAME]
	SQL_ReadResult(query,1,model,FMOD_NAME - 1)
	fac_take(id,SQL_ReadResult(query,0),model)
	formatex(g_FacSaved[id],charsmax(g_FacSaved[]),"%d %s",g_Faction[id],g_FacModel[id])

	return PLUGIN_CONTINUE
}

// on a roleplay map his team says which faction he is of; the kept model counts only for that one. His row is read after he came into the
// world, so the force has dressed him already: a model of the list it picked for him gives way to the kept one, so that a character comes
// back in the model it wore (not over a uniform, an admin's model, or a model of the list he chose himself)
fac_take(id,faction,const model[])
{
	if(faction < ARP_H9_TEAM_FIRST || faction > ARP_H9_TEAMS)
		return
	if(g_Faction[id] && !fmod_adventure())
	{
		if(faction != g_Faction[id] || !model[0] || !fmod_in(faction,model))
			return
		copy(g_FacModel[id],FMOD_NAME - 1,model)
		new live[FMOD_NAME]
		get_user_info(id,"model",live,FMOD_NAME - 1)
		if(g_Forced[id][0] && equali(live,g_Forced[id]) && !equali(live,model) && !g_Uniform[id][0] && !g_Staff[id][0])
		{
			copy(g_Forced[id],FMOD_NAME - 1,model)
			fmod_write(id,model)
		}
		return
	}

	g_Faction[id] = faction
	copy(g_FacModel[id],FMOD_NAME - 1,model)
	fmod_apply(id)
}

public fac_Save(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0],now[FMOD_NAME + 4]
	if(id < 1 || id > MAX_PLAYERS || !g_FacKey[id][0] || !g_Faction[id])
		return PLUGIN_CONTINUE

	formatex(now,charsmax(now),"%d %s",g_Faction[id],g_FacModel[id])
	if(equal(now,g_FacSaved[id]) || ARP_SqlHandle() == Empty_Handle)
		return PLUGIN_CONTINUE

	copy(g_FacSaved[id],charsmax(g_FacSaved[]),now)

	new key[72],model[FMOD_NAME * 2 + 2],query[300]
	copy(key,71,g_FacKey[id])
	ARP_SqlEscape(key,71)
	copy(model,charsmax(model),g_FacModel[id])
	ARP_SqlEscape(model,charsmax(model))
	formatex(query,299,"REPLACE INTO arp_h9_faction (authid,faction,model,updated) VALUES ('%s',%d,'%s',%d)",key,g_Faction[id],model,get_systime())
	ARP_CleverQuery(ARP_SqlHandle(),"fac_Done",query)

	return PLUGIN_CONTINUE
}

public fac_Done(failstate,Handle:query,error[],errnum,data[],size,Float:queuetime)
{
	#pragma unused query,data,size,queuetime

	if(failstate != TQUERY_SUCCESS || errnum)
		log_amx("[ARP] forced models: a character's faction could not be kept (%s).",error)

	return PLUGIN_CONTINUE
}

// ARP_H9Central (callfunc): his faction and the model of it he wore, for the central character's data; 0 for none
public H9Central_FactionGet(id,model[],len)
{
	model[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !g_Faction[id])
		return 0

	copy(model,len,g_FacModel[id])

	return g_Faction[id]
}

// the central character has been loaded: an answer of the local table still on its way is ignored
public H9Central_FactionLoad(id,faction,const model[])
{
	if(id < 1 || id > MAX_PLAYERS)
		return 0

	g_FacSeq[id]++
	if(fmod_adventure())
	{
		g_Faction[id] = 0
		g_FacModel[id][0] = 0
	}
	fac_take(id,faction,model)

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- a central admin's model (ARP_H9Central, callfunc)

// model: a folder of models/player, or "" to take the admin's model back. Returns 1 when done, 0 when the player is not one to dress, -1 when the model is not installed.
public H9Central_ModelSet(id,const model[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return 0

	new live[FMOD_NAME]
	get_user_info(id,"model",live,FMOD_NAME - 1)

	if(!model[0])
	{
		if(!g_Staff[id][0])
			return 1

		g_Staff[id][0] = 0
		g_Forced[id][0] = 0
		if(g_Own[id][0] && !equali(live,g_Own[id]))
			fmod_write(id,g_Own[id])

		// and then his uniform or his faction's rule
		fmod_apply(id)
		return 1
	}

	// a folder's name and nothing else: it goes into a path and into every player's game
	new len = strlen(model)
	if(len >= FMOD_NAME)
		return -1

	for(new i;i < len;i++)
		if(!isalnum(model[i]) && model[i] != '_' && model[i] != '-')
			return -1

	new path[96]
	formatex(path,95,"models/player/%s/%s.mdl",model,model)
	if(!file_exists(path))
		return -1

	// a model this plugin did not write is the player's own: he gets it back
	if(!g_Forced[id][0] || !equali(live,g_Forced[id]))
		copy(g_Own[id],FMOD_NAME - 1,live)

	copy(g_Staff[id],FMOD_NAME - 1,model)
	fmod_apply(id)

	return 1
}

// the admin's model he has now into out (len characters and the end): 1 when he has one
public H9Central_ModelGet(id,out[],len)
{
	out[0] = 0
	if(id < 1 || id > MAX_PLAYERS || !g_Staff[id][0])
		return 0

	copy(out,len,g_Staff[id])

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- uniforms (include\ApolloRP_H9Uniform.inc)

public _UniformRule(plugin,params)
	return fmod_uniform_rule() ? 1 : 0

public _UniformTeam(plugin,params)
{
	new id = get_param(1)

	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) ? fmod_team(id) : 0
}

public _UniformModelOn(plugin,params)
{
	new id = get_param(1),model[FMOD_NAME],bool:always = params >= 3 && get_param(3) != 0
	get_string(2,model,FMOD_NAME - 1)
	trim(model)

	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id) || !model[0] || (!always && !fmod_uniform_rule()))
		return 0

	new live[FMOD_NAME]
	get_user_info(id,"model",live,FMOD_NAME - 1)

	// the first uniform remembers the model he has now (his own, or the one the force gave him); a second one over it keeps that
	if(!g_Uniform[id][0])
		copy(g_Before[id],FMOD_NAME - 1,g_Staff[id][0] ? g_Own[id] : live)

	copy(g_Uniform[id],FMOD_NAME - 1,model)
	g_Sealed[id] = always

	// worn, but a central admin's model is what shows
	if(g_Staff[id][0])
		return 1

	copy(g_Forced[id],FMOD_NAME - 1,model)

	if(!equali(live,model))
		fmod_write(id,model)

	return 1
}

// the model he had before his uniform, which he gets back when he takes it off: 1 when he wears one
public _UniformBefore(plugin,params)
{
	new id = get_param(1)
	if(id < 1 || id > MAX_PLAYERS || !g_Uniform[id][0])
	{
		set_string(2,"",get_param(3))
		return 0
	}

	set_string(2,g_Staff[id][0] ? g_Own[id] : g_Before[id],get_param(3))

	return 1
}

public _UniformModelOff(plugin,params)
{
	new id = get_param(1)
	if(id < 1 || id > MAX_PLAYERS || !g_Uniform[id][0])
		return 0

	new back[FMOD_NAME]
	copy(back,FMOD_NAME - 1,g_Before[id])
	g_Uniform[id][0] = 0
	g_Before[id][0] = 0
	g_Sealed[id] = false

	if(!is_user_connected(id) || g_Staff[id][0])
		return 1

	new live[FMOD_NAME],team = fmod_dress(fmod_team(id))
	get_user_info(id,"model",live,FMOD_NAME - 1)

	// the force put the model back already (it stopped while he wore the uniform): nothing of the uniform is left on him
	if(!g_Forced[id][0] || !equali(live,g_Forced[id]))
		return 1

	if(fmod_listed(team))
	{
		// the model his player-made faction has; the model he had, when his faction's list holds it; else his own when the list has it, else one of the list
		new pick[FMOD_NAME]
		if(fmod_faction(id,pick))
			g_Chosen[id] = true
		else if(back[0] && fmod_in(team,back))
			copy(pick,FMOD_NAME - 1,back)
		else if(g_Own[id][0] && fmod_in(team,g_Own[id]))
			copy(pick,FMOD_NAME - 1,g_Own[id])
		else
			copy(pick,FMOD_NAME - 1,g_Models[team][random_num(0,g_Count[team] - 1)])

		copy(g_Forced[id],FMOD_NAME - 1,pick)
		if(!equali(live,pick))
			fmod_write(id,pick)

		return 1
	}

	// no force: his own model, else the one he had
	g_Forced[id][0] = 0
	if(g_Own[id][0])
		copy(back,FMOD_NAME - 1,g_Own[id])

	if(back[0] && !equali(live,back))
		fmod_write(id,back)

	return 1
}
