#include <amxmodx>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Teams>

// H9: ARP_ForceModel -- each faction's players wear a model of that faction's list (docs\ARP_SIEGE.txt, 8), and get their own model back when the force no longer needs to
// replace it.
//
// THE LISTS: arp_h9_models_msr, arp_h9_models_ins and arp_h9_models_pro, model names (the folders of models\player) split by ";". The Middle Sea Republic's and the
// Insurrection's defaults are every side model of the match modes' classes (ts_matchmode.cfg tsm_class1 to 8, each with all its variants, the Mech and the droids left
// out), the Insurrection's with its other installed ins_ and XCCPsgts models; the Proletarians' are the proletarian models the roaming citizens wear. A name that is not
// installed is left out of a list (the log says so once). Any model of his faction's list is the player's to wear: only a model outside it is replaced.
//
// THE RULE, while arp_h9_forcemodel is 1 and Apollo RP's team play runs (arp_teamplay_on): a player's faction is his team field (pev team, written by ARP_TS from his job).
// A model in his faction's list is kept, whatever he picks. Any other is replaced by his own model when that one is in the list, else by one of the list picked at random,
// and the model he had is remembered as his own. When he changes faction, the force is turned off, or team play stops, a model this plugin wrote is put back to his own
// model (or forced again from the new faction's list). A model he sets himself becomes his own model. Checked when his userinfo changes, when ARP_TS moves him
// (ARP_H9_TeamChanged) and once a second. TS writes no model on Apollo RP's teams (mp_teammodels_force 0), so nothing fights it. Bots are left to their own plugin:
// tsrp_roambots reads the same switch and lists for its citizens.
//
// Its cvars: arp_h9_forcemodel 0 (stock Apollo RP: models are the players' own; arp.cfg ships 1), the three lists, and arp_h9_pro_anymodel 0 (1: a Proletarian
// is left alone and wears any model he picks, custom ones too; the Proletarians' list is then only what the roaming citizens draw from). All read live.

#define FMOD_TASK 73611
#define FMOD_LIST 2048
#define FMOD_MODELS 128
#define FMOD_NAME 32

new p_Force
new p_ProAny
new p_List[ARP_H9_TEAMS + 1]
new p_TeamsOn

new g_Own[MAX_PLAYERS + 1][FMOD_NAME]           // the player's own model: what he chose, put back when the force no longer replaces it
new g_Forced[MAX_PLAYERS + 1][FMOD_NAME]        // the model this plugin wrote for him, empty when none
new bool:g_Writing[MAX_PLAYERS + 1]             // this plugin is writing his model key now

new g_From[ARP_H9_TEAMS + 1][FMOD_LIST]         // each list as it was last parsed
new g_Models[ARP_H9_TEAMS + 1][FMOD_MODELS][FMOD_NAME]
new g_Count[ARP_H9_TEAMS + 1]

public plugin_init()
{
	p_Force = register_cvar("arp_h9_forcemodel","0")
	p_List[ARP_H9_TEAM_MSR] = register_cvar("arp_h9_models_msr","repuheavy_pack;repuheavy_fem_pack;repuheavy_soot_blood;repuheavy_blooded;RepuHeavyGld;RepuHeavyGld_dust;RepuHeavyGld_soot;RepuHeavyGld_mud;RepuHeavyGld_blooded;RepuHeavyGld_stripped;RepuHeavyGld_sootbld;RepuHeavyGld_smashed;repughillie;repughillie_dust;repughillie_soot;repughillie_mud;repughillie_blooded;repughillie_stripped;repughillie_soot_blood;repughillie_smashed;HeavyTengu;RepuHeavyW;RepuHeavyW_dust;RepuHeavyW_soot;RepuHeavyW_mud;RepuHeavyW_blooded;RepuHeavyW_stripped;RepuHeavyW_soot_blood;RepuHeavyW_smashed;RepuHeavyM;RepuHeavyM_dust;RepuHeavyM_soot;RepuHeavyM_mud;RepuHeavyM_blooded;RepuHeavyM_stripped;RepuHeavyM_soot_blood;RepuHeavyM_smashed;RepuTengu;RepuTengu_dust;RepuTengu_soot;RepuTengu_mud;RepuTengu_blooded;RepuTengu_soot_blood;RepuTengu_smashed;RepuTengu_stripped;repuheavy_recon;reputengu_dust;reputengu_soot;reputengu_mud;reputengu_blooded;reputengu_soot_blood;reputengu_smashed;reputengu_stripped;RepuTenguCH;RepuTenguG;RepuTenguMR;RepuTenguO;RepuTenguP;RepuTenguR;RepuTenguW;RepuTenguW2;RepuTenguY")
	p_List[ARP_H9_TEAM_INSURRECTION] = register_cvar("arp_h9_models_ins","XCCPSoldier-wartorn;XCCPmutant;XCCPsgts_helmet_off;ins_proletarian;ins_prole_helm;XCCPsgts;XCCPsgg;ins_medic_belt;ins_medic_fem;XCCPRurik;XCCPRurik_battle-worn;XCCPRurik_scuffed;XCCPRurik_wrecked;ins_prole_fem;ins_prole_bfem;ins_medic;ins_medic_bfem;XCCPsgts_arctic;XCCPsgts_desert;XCCPsgts_mask_only;XCCPsgts_woodland;XCCPsgts_wrecked")
	p_List[ARP_H9_TEAM_PROLETARIAN] = register_cvar("arp_h9_models_pro","proletarian;proletarian_healthy;proletarian_dirty;prole_fem;prole_bfem")
	p_ProAny = register_cvar("arp_h9_pro_anymodel","0")

	register_forward(FM_ClientUserInfoChanged,"fmod_UserInfo",1)
	set_task(1.0,"fmod_Tick",FMOD_TASK,_,_,"b")
}

// The core runs this from its plugin_precache, before this plugin's plugin_init.
public ARP_Init()
	ARP_RegisterPlugin("ForceModel",ARP_VERSION,"H9","Each faction's players wear a model of its list, and get their own back")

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
	g_Forced[id][0] = 0
	g_Writing[id] = false
}

public client_disconnected(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	g_Own[id][0] = 0
	g_Forced[id][0] = 0
	g_Writing[id] = false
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
	}

	fmod_apply(id)

	return FMRES_IGNORED
}

public fmod_Tick()
{
	for(new id = 1;id <= MAX_PLAYERS;id++)
		if(is_user_connected(id))
			fmod_apply(id)
}

bool:fmod_on()
{
	if(!get_pcvar_num(p_Force))
		return false

	if(!p_TeamsOn)
		p_TeamsOn = get_cvar_pointer("arp_teamplay_on")

	return p_TeamsOn && get_pcvar_num(p_TeamsOn) > 0
}

forward bool:fmod_in(team,const model[])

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

	new live[FMOD_NAME],team = pev(id,pev_team)
	get_user_info(id,"model",live,FMOD_NAME - 1)

	if(!fmod_on() || team < ARP_H9_TEAM_FIRST || team > ARP_H9_TEAMS || !fmod_list(team) || (team == ARP_H9_TEAM_PROLETARIAN && get_pcvar_num(p_ProAny)))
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
		return

	// not his faction's: his own model when the list has it, else one of the list
	if(!g_Forced[id][0] || !equali(live,g_Forced[id]))
		copy(g_Own[id],FMOD_NAME - 1,live)

	new pick[FMOD_NAME]
	if(g_Own[id][0] && fmod_in(team,g_Own[id]))
		copy(pick,FMOD_NAME - 1,g_Own[id])
	else
		copy(pick,FMOD_NAME - 1,g_Models[team][random_num(0,g_Count[team] - 1)])

	copy(g_Forced[id],FMOD_NAME - 1,pick)
	fmod_write(id,pick)
}
