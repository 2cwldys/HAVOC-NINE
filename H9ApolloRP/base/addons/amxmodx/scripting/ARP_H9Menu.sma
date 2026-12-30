#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Pay>
#include <ApolloRP_VGui>
#include <h9_uinfo> // the one-flag userinfo keys, one by one or packed in _h9f (h9_uinfo_get)

// H9: the entries of ARP's client menu (arp_menu, say /menu). The core builds that menu from what plugins add to it while it is
// displayed (ARP_AddMenuItem, the Menu_Display event), and no plugin of this set added one, so it opened empty. These are the
// things a player looks for there; each is a command the player could type, and the entry runs it.
//
// "HUD options" begins with h9_minimize_all and h9_restore_all: every window and HUD panel on the screen to its tab or title row, and back. Text size is a menu of its own.
// "HUD options", for a player whose game draws ARP's HUD as panels (the H9 client: its userinfo key _h9arphud is set), opens a menu of its own
// (an H9 panel, the text menu for every other game) that stuffs the H9 client's commands: h9_hud_reopen (every HUD panel closed by its X comes
// back), h9_hud_scale up, down and reset (cl_h9_vgui_scale, every H9 panel's size), and h9_hud_toggle (cl_h9_arphud: the panels or the server's
// text HUD), and h9_text_scale up, down and reset (cl_h9_fontscale, the size of the text in the panels and menus; reset is the screen's own,
// bigger on a 1440p or 4K screen). A server may not set a client's cvar, so each is a command of the client. The menu comes back after each
// size step; after a text step a moment later, once the client has made its text again, so it is drawn at the new size.

new const g_HudMenu[] = "ARP_H9Menu_Hud"
new const g_TextMenu[] = "ARP_H9Menu_Text"
new const g_RadarMenu[] = "ARP_H9Menu_Radar"

public plugin_precache()
	arpvgui_precache()

public plugin_init()
{
	arpvgui_init("arpmenu")
	register_menucmd(register_menuid(g_HudMenu),MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_4|MENU_KEY_5|MENU_KEY_6|MENU_KEY_7|MENU_KEY_8|MENU_KEY_9|MENU_KEY_0,"HudMenuKey")
	register_menucmd(register_menuid(g_TextMenu),MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_0,"TextMenuKey")
	register_menucmd(register_menuid(g_RadarMenu),MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_4|MENU_KEY_5|MENU_KEY_0,"RadarMenuKey")
	register_clcmd("arp_h9_radarmenu","CmdRadarMenu")
	register_clcmd("h9_arp_radar_menu","CmdRadarOld")
}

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
	// and has objectives: their window comes back after its X (msscript's command; a game without the window reads them)
	else
		ARP_AddMenuItem(id,"Objectives","MenuObjectives")
	// the attachments of the weapon in his hands (h9_attachments, while its cvar h9_attachments is on)
	if(cvar_exists("h9_attachments") && get_cvar_num("h9_attachments"))
		ARP_AddMenuItem(id,"Weapon attachments","MenuAttachments")
	// the pilot's menu of the mech he is in (ARP_H9Mech: climb out, its health and ammunition)
	if(callfunc_begin("H9Mech_Piloting","ARP_H9Mech.amxx") == 1)
	{
		callfunc_push_int(id)
		if(callfunc_end() == 1)
			ARP_AddMenuItem(id,"Your mech","MenuMech")
	}
	// the H9 client's HUD options: only a game that draws the HUD as panels has their commands
	new Hud[4]
	h9_uinfo_get(id,"_h9arphud",Hud,3)
	if(Hud[0])
		ARP_AddMenuItem(id,"HUD options","MenuHud")
	ARP_AddMenuItem(id,"Commands","MenuCommands")

	// a handler's return value is the event's veto: a non-zero one stops the core showing the menu it has just been given
	return PLUGIN_CONTINUE
}

public MenuInventory(id)
	client_cmd(id,"say /items")

public MenuJobs(id)
	client_cmd(id,"arp_joblist")

public MenuObjectives(id)
	client_cmd(id,"ms_objective")

public MenuAttachments(id)
	client_cmd(id,"attachment")

public MenuMech(id)
	client_cmd(id,"arp_mech")

public MenuCommands(id)
	client_cmd(id,"arp_help")

public MenuHud(id)
	ShowHudMenu(id)

ShowHudMenu(id)
{
	new Text[400]
	formatex(Text,charsmax(Text),"HUD options^n^n\w1. Minimize all^n2. Restore all^n3. Show closed HUD panels^n4. HUD bigger^n5. HUD smaller^n6. HUD size back to normal^n7. HUD panels on/off^n8. Text size^n9. Radar^n^n0. Close")
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_4|MENU_KEY_5|MENU_KEY_6|MENU_KEY_7|MENU_KEY_8|MENU_KEY_9|MENU_KEY_0,Text,-1,g_HudMenu,"arpmenu.hud")
}

public HudMenuKey(id,Key)
{
	switch(Key)
	{
		case 0: client_cmd(id,"h9_minimize_all")
		case 1: client_cmd(id,"h9_restore_all")
		case 2: client_cmd(id,"h9_hud_reopen")
		case 3: client_cmd(id,"h9_hud_scale up")
		case 4: client_cmd(id,"h9_hud_scale down")
		case 5: client_cmd(id,"h9_hud_scale reset")
		case 6: client_cmd(id,"h9_hud_toggle")
		case 7: ShowTextMenu(id)
		case 8: client_cmd(id,"h9_arp_radar_menu")
	}
	// the size steps bring the menu back, so they can press again
	if(Key >= 3 && Key <= 5)
		ShowHudMenu(id)
	return PLUGIN_HANDLED
}

// "Radar": the game is asked whether it shows one (its command h9_arp_radar_menu) and answers with arp_h9_radarmenu 1 or 0, so that the first line
// says what it does: Hide radar, or Show radar. Every choice asks again, and the menu comes back by its new name.
public CmdRadarMenu(id)
{
	new Arg[4],Text[256]
	read_argv(1,Arg,3)
	formatex(Text,charsmax(Text),"Radar^n^n\w1. %s radar^n2. Radar bigger^n3. Radar smaller^n4. Radar size back to normal^n5. Reset radar to defaults^n^n0. Close",str_to_num(Arg) ? "Hide" : "Show")
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_4|MENU_KEY_5|MENU_KEY_0,Text,-1,g_RadarMenu,"arpmenu.radar")
	return PLUGIN_HANDLED
}

// An older game does not know the question and hands it on to the server: it can switch its radar, no more
public CmdRadarOld(id)
{
	client_cmd(id,"h9_arp_radar_toggle")
	return PLUGIN_HANDLED
}

public RadarMenuKey(id,Key)
{
	switch(Key)
	{
		case 0: client_cmd(id,"h9_arp_radar_toggle;h9_arp_radar_menu")
		case 1: client_cmd(id,"h9_arp_radar_scale up;h9_arp_radar_menu")
		case 2: client_cmd(id,"h9_arp_radar_scale down;h9_arp_radar_menu")
		case 3: client_cmd(id,"h9_arp_radar_scale reset;h9_arp_radar_menu")
		case 4: client_cmd(id,"h9_arp_radar_reset;h9_arp_radar_menu")
	}
	return PLUGIN_HANDLED
}

ShowTextMenu(id)
{
	new Text[128]
	copy(Text,charsmax(Text),"Text size^n^n\w1. Text bigger^n2. Text smaller^n3. Text size automatic^n^n0. Close")
	arpvgui_show_menu(id,MENU_KEY_1|MENU_KEY_2|MENU_KEY_3|MENU_KEY_0,Text,-1,g_TextMenu,"arpmenu.text")
}

public TextMenuKey(id,Key)
{
	switch(Key)
	{
		case 0: client_cmd(id,"h9_text_scale up")
		case 1: client_cmd(id,"h9_text_scale down")
		case 2: client_cmd(id,"h9_text_scale reset")
	}
	// a moment later the menu is back, in the new text
	if(Key >= 0 && Key <= 2)
	{
		remove_task(id)
		set_task(0.3,"TextMenuAgain",id)
	}
	return PLUGIN_HANDLED
}

public TextMenuAgain(id)
{
	if(is_user_connected(id))
		ShowTextMenu(id)
}

public client_disconnected(id)
	remove_task(id)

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
