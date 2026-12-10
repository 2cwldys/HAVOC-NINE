#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Pay>

// H9: the entries of ARP's client menu (arp_menu, say /menu). The core builds that menu from what plugins add to it while it is
// displayed (ARP_AddMenuItem, the Menu_Display event), and no plugin of this set added one, so it opened empty. These are the
// things a player looks for there; each is a command the player could type, and the entry runs it.

public ARP_Error(const Reason[])
	pause("d")

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Menu",ARP_VERSION,"H9","Adds H9's entries to the ARP client menu")

	ARP_RegisterEvent("Menu_Display","EventMenuDisplay")
}

public EventMenuDisplay(Name[],Data[],Len)
{
	// arp_h9 0 (ARP_H9Switch): the menu as stock Apollo RP has it
	if(cvar_exists("arp_h9") && !get_cvar_num("arp_h9"))
		return PLUGIN_CONTINUE

	new id = Data[0]

	ARP_AddMenuItem(id,"Inventory","MenuInventory")
	ARP_AddMenuItem(id,"My money and job","MenuAccount")
	// an adventure map has no jobs
	new Map[8]
	get_mapname(Map,7)
	if(!equali(Map,"adv_",4))
		ARP_AddMenuItem(id,"Jobs on this map","MenuJobs")
	// the attachments of the weapon in his hands (h9_attachments, while its cvar h9_attachments is on)
	if(cvar_exists("h9_attachments") && get_cvar_num("h9_attachments"))
		ARP_AddMenuItem(id,"Weapon attachments","MenuAttachments")
	ARP_AddMenuItem(id,"Commands","MenuCommands")

	// a handler's return value is the event's veto: a non-zero one stops the core showing the menu it has just been given
	return PLUGIN_CONTINUE
}

public MenuInventory(id)
	client_cmd(id,"say /items")

public MenuJobs(id)
	client_cmd(id,"arp_joblist")

public MenuAttachments(id)
	client_cmd(id,"attachment")

public MenuCommands(id)
	client_cmd(id,"arp_help")

public MenuAccount(id)
{
	if(!ARP_PlayerReady(id))
	{
		client_print(id,print_chat,"[ARP] Your account is still loading.")
		return
	}

	client_print(id,print_chat,"[ARP] Wallet: $%d  Bank: $%d",ARP_GetUserWallet(id),ARP_GetUserBank(id))

	new JobId = ARP_GetUserJobId(id)
	if(ARP_ValidJobId(JobId))
	{
		new JobName[64]
		ARP_H9_JobShown(id,JobName,63)
		client_print(id,print_chat,"[ARP] Job: %s  Salary: $%d/hr  Payday in %d minutes",JobName,ARP_H9_PerHour(ARP_GetJobSalary(JobId),ARP_H9_RankPay(id)),ARP_GetPayday())
	}
	else
		client_print(id,print_chat,"[ARP] Job: none on this map")
}
