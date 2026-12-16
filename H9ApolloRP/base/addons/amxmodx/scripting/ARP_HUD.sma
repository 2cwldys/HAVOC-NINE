#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Pay>
#include <ApolloRP_H9Wanted>

new p_HudTitle
new p_Hostname
new p_Attack     // H9: arp_h9_wanted_attack (ARP_H9Wanted)
new p_Adventure  // H9: arp_h9_adventure_on (ARP_Core): the short panel of an adventure map
new p_Credits  // H9: arp_h9_credits, which ARP_Inventory registers: 1 words the wallet line Credits, 0 is stock ARP's Wallet
new g_PiecePlugin = -2,g_PieceFunc = -1  // H9: ARP_H9PiecePay and its H9Piece_Job, looked up once (-1: it does not run)

public ARP_Error(const Reason[])
	pause("d")

public ARP_Init()
{
	ARP_RegisterPlugin("HUD",ARP_VERSION,"The Apollo RP Team","Displays basic HUD information")
	
	p_HudTitle = register_cvar("arp_hud_title","« #hostname# »")
	p_Hostname = get_cvar_pointer("hostname")
	
	ARP_RegisterEvent("HUD_Render","EventHudRender")
}

// H9: the factions that have a bounty on him (ARP_H9Wanted), a line for each. Five steps: any bounty, then from a quarter, half, all and five times of what makes a faction's patrols
// attack on sight (arp_h9_wanted_attack)
wanted_lines(id)
{
	if(!is_user_alive(id) || !ARP_PlayerReady(id) || is_plugin_loaded("ARP_H9Wanted.amxx",true) < 0)
		return

	static Text[360],Row[96]
	Text[0] = 0
	if(callfunc_begin("H9Wanted_List","ARP_H9Wanted.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_array(Text,sizeof Text,true)
	callfunc_push_int(charsmax(Text))
	if(callfunc_end() < 1)
		return

	if(!p_Attack)
		p_Attack = get_cvar_pointer("arp_h9_wanted_attack")
	new Attack = p_Attack ? get_pcvar_num(p_Attack) : 0

	new At,Side[8],Title[48],Sum[16],Sight[4]
	while(Text[At])
	{
		new n
		while(Text[At] && Text[At] != '^n')
		{
			if(n < charsmax(Row))
				Row[n++] = Text[At]
			At++
		}
		Row[n] = 0
		if(Text[At])
			At++

		strtok(Row,Side,charsmax(Side),Row,charsmax(Row),'|')
		strtok(Row,Title,charsmax(Title),Row,charsmax(Row),'|')
		strtok(Row,Sum,charsmax(Sum),Sight,charsmax(Sight),'|')
		new Bounty = str_to_num(Sum),Team = str_to_num(Side)
		if(Bounty < 1)
			continue

		new Stars = h9_stars(Bounty,Attack)
		ARP_AddHudItemKind(id,HUD_SEC,0,Team == ARP_H9_TEAM_MSR ? HUDK_WANTED_MSR : Team == ARP_H9_TEAM_INSURRECTION ? HUDK_WANTED_INS : HUDK_WANTED_FAC,"Wanted, %s: %d of 5, $%d%s",Title,Stars,Bounty,Sight[0] == '1' ? ", on sight" : "")
	}
}

public EventHudRender(Name[],Data[],Len)
{
	if(Data[1] == HUD_SEC)
		wanted_lines(Data[0])
	if(Data[1] != HUD_PRIM)
		return
	
	new id = Data[0]
	
	static Temp[64],Title[256],Hostname[128]
	
	get_pcvar_string(p_HudTitle,Title,255)
	get_pcvar_string(p_Hostname,Hostname,127)
			
	replace_all(Title,255,"#hostname#",Hostname)
	replace_all(Title,255,"\n","^n")
	
	// H9: on an adventure map: who he is, his money and his rank. No payday and no salary: an adventure pays none
	if(!p_Adventure)
		p_Adventure = get_cvar_pointer("arp_h9_adventure_on")
	if(p_Adventure && get_pcvar_num(p_Adventure))
	{
		if(!is_user_alive(id) || !ARP_PlayerReady(id))
			return
		
		get_user_name(id,Temp,63)
		ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_TITLE,"%s",Temp)
		ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_WALLET,"Credits: $%d",ARP_GetUserWallet(id))
		ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_BANK,"Bank: $%d",ARP_GetUserBank(id))
		
		ARP_H9_JobShown(id,Temp,63)
		if(Temp[0])
			ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_JOB,"Job: %s",Temp)
		return
	}
	
	ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_TITLE,Title)
	ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_TITLE," ")
	
	if(ARP_SqlHandle() == Empty_Handle)
	{
		ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_STATUS,"SERVER MALFUNCTIONING:")
		ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_STATUS,"Your account will not be saved.")
	}
	else if(!is_user_alive(id)) ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_STATUS,"You are currently dead/spectating...")
	else if(!ARP_PlayerReady(id)) ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_STATUS,"Please wait while your account is loaded...")
	else
	{
		new JobID = ARP_GetUserJobId(id)
		
		if(!p_Credits)
				p_Credits = get_cvar_pointer("arp_h9_credits")

			if(p_Credits && get_pcvar_num(p_Credits))
				ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_WALLET,"Credits: $%d",ARP_GetUserWallet(id))
			else
				ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_WALLET,"Wallet: $%d",ARP_GetUserWallet(id))
		ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_BANK,"Bank: $%d",ARP_GetUserBank(id))
		
		if(ARP_ValidJobId(JobID))
		{
			ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_PAYDAY,"Payday: %dm",ARP_GetPayday())
			// H9: a job paid by work (ARP_H9PiecePay) shows what was earned for the next payday in the place of a salary
			if(H9_PieceJob(id))
				ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_SALARY,"Earned: $%d (paid by work)",ARP_H9_Earned(id))
			else
				ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_SALARY,"Salary: $%d/hr",ARP_H9_PerHour(ARP_GetJobSalary(JobID),ARP_H9_RankPay(id)))
			ARP_H9_JobShown(id,Temp,63)
			ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_JOB,"Job: %s",Temp)
		}
		else
			ARP_AddHudItemKind(id,HUD_PRIM,0,HUDK_JOB,"Job: INVALID (contact admin)")
	}
}

// H9: 1 when ARP_H9PiecePay pays his job by work (docs\ARP_FACTORY_PAY.txt)
H9_PieceJob(id)
{
	if(g_PiecePlugin == -2)
	{
		g_PiecePlugin = find_plugin_byfile("ARP_H9PiecePay.amxx")
		g_PieceFunc = g_PiecePlugin >= 0 ? get_func_id("H9Piece_Job",g_PiecePlugin) : -1
	}
	if(g_PiecePlugin < 0 || g_PieceFunc < 0 || callfunc_begin_i(g_PieceFunc,g_PiecePlugin) != 1)
		return 0
	callfunc_push_int(id)

	return callfunc_end()
}
