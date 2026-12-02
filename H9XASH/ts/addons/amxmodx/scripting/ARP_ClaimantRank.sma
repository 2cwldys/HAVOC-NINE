#include <amxmodx>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>

// H9: ARP_ClaimantRank -- the claimant of a town the Proletarians hold is their highest authority: he holds the top Labor Protection job and its hiring letters for as long as
// the Proletarians hold a town he claimed (docs\ARP_SIEGE.txt, 7).
//
// THE RANK: arp_h9_claimant_job (arp.cfg ships "Chief of Protection", the eighth Labor Protection job of the hive) is set as his job, and the letters of arp_h9_claimant_right
// (arp.cfg ships "pqr", the hiring tiers of all eight jobs) are added to his job right, so he hires and promotes the whole ladder with arp_employ as any Chief of Protection
// given those letters does. He is given them when he is in the game with his character loaded: at once after his claim (or an administrator's hand-over naming him), or as
// soon as he comes in when he was away; once a claim, so an administrator's later arp_setjob stands until the next claim or map.
//
// LOSING IT: when a town he claimed stops being the Proletarians' (a siege claim by another side, an administrator's hand-over) or gets another claimant, and he is the
// claimant of no other Proletarian town, a job that is still arp_h9_claimant_job becomes Unemployed and the letters of arp_h9_claimant_right are taken out of his job right:
// on his character at once when he is in the game, else in the database (the users table's jobname and jobright of his key), which he finds at his next join. A job he has
// changed to since is left as it is.
//
// Its cvars: arp_h9_claimant_job "" (stock: no job is given; arp.cfg ships "Chief of Protection") and arp_h9_claimant_right "" (no letters; arp.cfg ships "pqr"). Read when
// they are used. Without ARP_Siege the plugin idles.

#define CR_TASK 73651
#define CR_TOWNS 16
#define CR_KEY 36

new p_Job
new p_Right

new bool:g_NoSiege
new g_CrKey[CR_TOWNS][CR_KEY]                     // the claimant of each town the Proletarians hold, "" for none
new g_CrGiven[CR_TOWNS][CR_KEY]                   // the claimant the rank has been given to for that town on this map

public plugin_natives()
	set_native_filter("cr_NativeFilter")

public cr_NativeFilter(const name[],index,trap)
{
	#pragma unused index

	if(equal(name,"ARP_H9_",7))
	{
		g_NoSiege = true

		return PLUGIN_HANDLED
	}

	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED
}

public plugin_init()
{
	p_Job = register_cvar("arp_h9_claimant_job","")
	p_Right = register_cvar("arp_h9_claimant_right","")

	if(!g_NoSiege)
		set_task(1.0,"cr_Tick",CR_TASK,_,_,"b")
}

// The core runs this from its plugin_precache, before this plugin's plugin_init.
public ARP_Init()
	ARP_RegisterPlugin("ClaimantRank",ARP_VERSION,"H9","The claimant of a Proletarian town holds their top job and its hiring letters while they hold it")

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	remove_task(CR_TASK)
	pause("d")
}

// the claimant of town i while the Proletarians hold it, else ""
cr_claimant(i,key[],len)
{
	key[0] = 0

	new town[16]
	if(!ARP_H9_TownKey(i,town,charsmax(town)))
		return

	if(ARP_H9_TownHolder(town) == ARP_H9_HOLDER_PRO)
		ARP_H9_TownClaimant(town,key,len)
}

public cr_Tick()
{
	new count = min(ARP_H9_TownCount(),CR_TOWNS)

	// read again each second (ARP_Siege reads the holders from the database after the map starts); a change between two reads comes with ARP_H9_TownChanged, while
	// these still name the claimants from before it
	for(new i;i < count;i++)
		cr_claimant(i,g_CrKey[i],CR_KEY - 1)

	new job[33]
	get_pcvar_string(p_Job,job,charsmax(job))
	if(!job[0])
		return

	for(new i;i < count;i++)
	{
		if(!g_CrKey[i][0] || equal(g_CrGiven[i],g_CrKey[i]))
			continue

		new id = cr_id_of(g_CrKey[i])
		if(!id)
			continue

		cr_give(id,job)
		copy(g_CrGiven[i],CR_KEY - 1,g_CrKey[i])
	}
}

public ARP_H9_TownChanged(const town[],oldfaction,newfaction,claimant)
{
	#pragma unused oldfaction,newfaction,claimant

	new count = min(ARP_H9_TownCount(),CR_TOWNS),key[16]

	for(new i;i < count;i++)
	{
		if(!ARP_H9_TownKey(i,key,charsmax(key)) || !equali(key,town))
			continue

		new old[CR_KEY]
		copy(old,CR_KEY - 1,g_CrKey[i])
		cr_claimant(i,g_CrKey[i],CR_KEY - 1)

		if(old[0] && !equal(old,g_CrKey[i]) && !cr_claims_any(old))
			cr_take(old)

		return
	}
}

bool:cr_claims_any(const key[])
{
	new count = min(ARP_H9_TownCount(),CR_TOWNS)

	for(new i;i < count;i++)
		if(equal(g_CrKey[i],key))
			return true

	return false
}

// the slot of the player whose loaded character has this key, 0 when he is not in the game
cr_id_of(const key[])
{
	new players[MAX_PLAYERS],num,k[CR_KEY]
	get_players(players,num)

	for(new n;n < num;n++)
	{
		new id = players[n]
		if(is_user_bot(id) || !ARP_PlayerReady(id))
			continue

		ARP_GetUserKey(id,k,CR_KEY - 1)
		if(equal(k,key))
			return id
	}

	return 0
}

cr_give(id,const job[])
{
	new Results[1],search[33]
	copy(search,charsmax(search),job)
	if(!ARP_FindJobId(search,Results,1))
	{
		log_amx("[SIEGE] arp_h9_claimant_job: no job named ^"%s^" on this map, the claimant keeps his own.",job)
		return
	}

	if(ARP_GetUserJobId(id) != Results[0])
		ARP_SetUserJobId(id,Results[0])

	new right[27]
	get_pcvar_string(p_Right,right,charsmax(right))
	if(right[0])
		ARP_SetUserJobRight(id,ARP_GetUserJobRight(id) | ARP_AccessToInt(right))

	new name[33]
	get_user_name(id,name,charsmax(name))
	ARP_ClientPrint(id,"As the claimant you are %s, the Proletarians' highest authority, for as long as they hold your town.",job)
	log_amx("[SIEGE] claimant %s is %s now (job right +%s)",name,job,right)
}

cr_take(const key[])
{
	new job[33],right[27]
	get_pcvar_string(p_Job,job,charsmax(job))
	get_pcvar_string(p_Right,right,charsmax(right))
	if(!job[0])
		return

	new Results[1],Unemployed[1]
	if(!ARP_FindJobId(job,Results,1) || !ARP_FindJobId("Unemployed",Unemployed,1))
		return

	new id = cr_id_of(key)
	if(id)
	{
		if(ARP_GetUserJobId(id) == Results[0])
			ARP_SetUserJobId(id,Unemployed[0])

		if(right[0])
			ARP_SetUserJobRight(id,ARP_GetUserJobRight(id) & ~ARP_AccessToInt(right))

		ARP_ClientPrint(id,"Your town is lost: you are no longer the claimant, and no longer %s.",job)
		log_amx("[SIEGE] the claimant %s lost the town: Unemployed, job right -%s",key,right)
		return
	}

	// away: his saved character, which he finds at his next join
	new table[64],qkey[80],qjob[80],strip[256],query[512]
	ARP_GetTable(USERS,table,charsmax(table))
	copy(qkey,charsmax(qkey),key)
	ARP_SqlEscape(qkey,charsmax(qkey))
	copy(qjob,charsmax(qjob),job)
	ARP_SqlEscape(qjob,charsmax(qjob))

	copy(strip,charsmax(strip),"jobright")
	for(new i;right[i];i++)
		format(strip,charsmax(strip),"REPLACE(%s,'%c','')",strip,right[i])

	formatex(query,charsmax(query),"UPDATE %s SET jobname='Unemployed',jobright=%s WHERE authid='%s' AND jobname='%s'",table,strip,qkey,qjob)
	ARP_CleverQuery(ARP_SqlHandle(),"cr_Done",query)
	log_amx("[SIEGE] the claimant %s lost the town while away: his saved job is Unemployed, job right -%s",key,right)
}

public cr_Done(FailState,Handle:Query,Error[],Errcode,Data[],DataSize)
{
	if(FailState != TQUERY_SUCCESS)
		log_amx("[SIEGE] the away claimant's character could not be written: %s",Error)
}
