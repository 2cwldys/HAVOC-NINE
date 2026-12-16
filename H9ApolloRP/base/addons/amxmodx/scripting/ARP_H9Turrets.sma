#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_Player>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cfg>
#include <h9_vgui>

// H9: ARP_H9Turrets -- a faction's sentry turret (arp_h9_turrets 1). The Republic's and the Insurrection's recruiters sell one to their members for arp_h9_turret_price;
// using the item sets it down before the player, and the use key on it or .pickup (ts_matchmode) packs it up again. The turret is ts_matchmode's sentry turret
// (TSM_RpTurretPlace), blue for the Republic and red for the Insurrection.
//
// THE ITEM is used up when its turret is set down, and one turret of a player stands at a time. Not on a ship's deck (its brush, its parts or its ramp: "A turret
// can't stand on a ship."): a turret stays where it stands, and would hang in the air once the ship had gone. Whenever the turret goes without being destroyed (packed up, he leaves,
// ts_matchmode clears the turrets) the item comes back (H9Turret_Back). A save while it stands counts it as the item (EventSave), so a map change or a crash leaves
// it in his inventory. Destroyed, it is gone.
//
// WHOM IT FIRES AT (H9Turret_Foe): the other of the two sides; a side at war with its own (ARP_H9Factions' relations); a player its side wants on sight (ARP_H9Wanted's
// H9Law_OnSight), whatever team he is on, its own included; and the monsters (ts_matchmode). Never its own side otherwise, and nobody of its side hurts it.
//
// OTHER PLUGINS: ARP_NPCs calls H9Turret_Price and H9Turret_Buy for the recruiters' sale; ts_matchmode calls H9Turret_Side, H9Turret_Foe and H9Turret_Back.

#define TU_NAME "Faction Turret"
#define TU_DESC "A sentry turret for your faction. Use it to set it down; the use key on it or .pickup packs it up. One in the field at a time."
#define TU_LEND_TASK 6230

new p_On
new p_Price
new g_Item
new bool:g_Lent[MAX_PLAYERS + 1]   // an item given for a save while his turret stands, taken back right after

public plugin_init()
{
	register_plugin("ARP - H9 Turrets","1.0","HAVOC 9")

	// 1: the recruiters of the Republic and the Insurrection sell faction turrets to their members. 0: none are sold or set down (stock ARP)
	p_On = register_cvar("arp_h9_turrets","0")
	p_Price = register_cvar("arp_h9_turret_price","10000")
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Turrets","1.0","HAVOC 9","Faction sentry turrets")
	ARP_RegisterEvent("Player_Save","EventSave")
}

public client_disconnect(id)
{
	remove_task(TU_LEND_TASK + id)
	g_Lent[id] = false
}

public ARP_Error(const Reason[])
	pause("d")

public ARP_RegisterItems()
{
	if(!h9_cfg_num("arp_h9_turrets",0))
		return

	g_Item = ARP_RegisterItem(TU_NAME,"Turret",TU_DESC,0)
}

// ---------------------------------------------------------------------------------------------------------------------- the side

// The side a player stands on: ARP_H9_SideOf while team play runs; without it the core's rule from his job's letters (a police, medical or g letter the Republic's, a
// letter of arp_h9_insurgent_access the Insurrection's), his faction, else the Proletarians'. A bot without a job: its team field.
side_of(id)
{
	new side = ARP_H9_SideOf(id)
	if(side)
		return side
	if(is_user_bot(id))
		return pev(id,pev_team)

	new letters[JOB_ACCESSES + 1],access = ARP_GetUserAccess(id),msr
	get_cvar_string(g_PoliceAccessCvar,letters,JOB_ACCESSES)
	msr = ARP_AccessToInt(letters)
	get_cvar_string("arp_medical_access",letters,JOB_ACCESSES)
	msr |= ARP_AccessToInt(letters)
	copy(letters,JOB_ACCESSES,"g")
	msr |= ARP_AccessToInt(letters)
	if(access & msr)
		return ARP_H9_TEAM_MSR

	get_cvar_string("arp_h9_insurgent_access",letters,JOB_ACCESSES)
	if(access & ARP_AccessToInt(letters))
		return ARP_H9_TEAM_INSURRECTION

	new faction = ARP_H9_FactionOf(id)

	return faction ? ARP_H9_SIDE_BASE + faction : ARP_H9_TEAM_PROLETARIAN
}

// ARP_H9Wanted (callfunc): whether this side's bots attack him on sight
wanted_by(id,side)
{
	if(callfunc_begin("H9Law_OnSight","ARP_H9Wanted.amxx") != 1)
		return 0
	callfunc_push_int(id)
	callfunc_push_int(side)

	return callfunc_end()
}

// ts_matchmode (callfunc): the answer of one of its TSM_RpTurret publics, -1 when it does not run
tsm_call(const func[],a,b)
{
	if(callfunc_begin(func,"ts_matchmode.amxx") != 1)
		return -1
	callfunc_push_int(a)
	callfunc_push_int(b)

	return callfunc_end()
}

// ---------------------------------------------------------------------------------------------------------------------- the item

public Turret(id,item)
{
	if(!get_pcvar_num(p_On) || !is_user_alive(id))
		return

	new side = side_of(id)
	if(side != ARP_H9_TEAM_MSR && side != ARP_H9_TEAM_INSURRECTION)
	{
		ARP_ClientPrint(id,"A faction turret serves the Republic or the Insurrection. Join one first.")
		return
	}

	new standing = tsm_call("TSM_RpTurretCount",id,0)
	if(standing < 0)
	{
		ARP_ClientPrint(id,"Turrets cannot be set down on this server.")
		return
	}
	if(standing >= 1)
	{
		ARP_ClientPrint(id,"You have a turret in the field already. Pack it up first: the use key on it, or .pickup.")
		return
	}

	// a turret stays where it was set down: on a ship's deck it would hang in the air once the ship has gone
	if(ship_part(turret_floor(id)))
	{
		ARP_ClientPrint(id,"A turret can't stand on a ship.")
		return
	}

	if(tsm_call("TSM_RpTurretPlace",id,side) == 1)
		ARP_SetUserItemNum(id,item,max(ARP_GetUserItemNum(id,item) - 1,0))
}

// What ts_matchmode's turret_place would stand his turret on: 64 units ahead of him at his height, then down to the floor (up to 160 units). The entity, 0 the
// world or nothing
turret_floor(id)
{
	new Float:org[3],Float:ang[3],Float:spot[3],Float:down[3],Float:frac
	pev(id,pev_origin,org)
	pev(id,pev_v_angle,ang)
	spot[0] = org[0] + floatcos(ang[1],degrees) * 64.0
	spot[1] = org[1] + floatsin(ang[1],degrees) * 64.0
	spot[2] = org[2]
	down[0] = spot[0]
	down[1] = spot[1]
	down[2] = spot[2] - 160.0
	engfunc(EngFunc_TraceLine,spot,down,0,id,0)
	get_tr2(0,TR_flFraction,frac)

	return frac < 1.0 ? max(get_tr2(0,TR_pHit),0) : 0
}

// A ship's own brush or a part it placed (h9_subbsp.cpp: the ship is an info_h9_subbsp, what it placed has euser4 the ship), its ramp too
bool:ship_part(ent)
{
	new cls[24]
	if(ent < 1 || !pev_valid(ent))
		return false
	pev(ent,pev_classname,cls,charsmax(cls))
	if(equal(cls,"info_h9_subbsp"))
		return true
	new ship = pev(ent,pev_euser4)
	if(ship < 1 || !pev_valid(ship))
		return false
	pev(ship,pev_classname,cls,charsmax(cls))

	return equal(cls,"info_h9_subbsp") ? true : false
}

// ARP saves him (its timer, a map's end, his leaving): a turret of his in the field is saved as its item. The item is taken back a moment later, unless he is
// leaving or the map is ending, when the turret goes with it.
public EventSave(Name[],Data[],Len)
{
	#pragma unused Name,Len

	new id = Data[0]
	if(!g_Item || id < 1 || id > MAX_PLAYERS || g_Lent[id] || tsm_call("TSM_RpTurretCount",id,0) < 1)
		return PLUGIN_CONTINUE

	ARP_SetUserItemNum(id,g_Item,ARP_GetUserItemNum(id,g_Item) + 1)
	if(!Data[1])
	{
		g_Lent[id] = true
		set_task(0.1,"Unlend",TU_LEND_TASK + id)
	}

	return PLUGIN_CONTINUE
}

public Unlend(task)
{
	new id = task - TU_LEND_TASK
	if(!g_Lent[id])
		return

	g_Lent[id] = false
	if(is_user_connected(id))
		ARP_SetUserItemNum(id,g_Item,max(ARP_GetUserItemNum(id,g_Item) - 1,0))
}

// ---------------------------------------------------------------------------------------------------------------------- ts_matchmode (callfunc)

// the side a turret's damage and whom it fires at are judged by
public H9Turret_Side(id,unused)
{
	#pragma unused unused
	return id >= 1 && id <= MAX_PLAYERS && is_user_connected(id) ? side_of(id) : 0
}

// whether the turrets of a side (1 the Republic, 2 the Insurrection) fire at him
public H9Turret_Foe(side,id)
{
	if(!get_pcvar_num(p_On) || id < 1 || id > MAX_PLAYERS || !is_user_alive(id) || (side != ARP_H9_TEAM_MSR && side != ARP_H9_TEAM_INSURRECTION))
		return 0

	new his = side_of(id)
	if(his != side && (his == ARP_H9_TEAM_MSR || his == ARP_H9_TEAM_INSURRECTION))
		return 1
	if(his != side && his > 0 && ARP_H9_Relation(side,his) == H9_REL_WAR)
		return 1

	return !is_user_bot(id) && wanted_by(id,side) > 0 ? 1 : 0
}

// its owner's turret went without being destroyed (packed up, he leaves, the turrets were cleared): its item comes back
public H9Turret_Back(id,unused)
{
	#pragma unused unused
	if(!g_Item || id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return 0

	ARP_SetUserItemNum(id,g_Item,ARP_GetUserItemNum(id,g_Item) + 1)

	return 1
}

// ---------------------------------------------------------------------------------------------------------------------- the recruiters' sale (ARP_NPCs, callfunc)

// what a turret costs at a recruiter's; -1: it is not sold
public H9Turret_Price()
	return g_Item && get_pcvar_num(p_On) && is_plugin_loaded("ts_matchmode.amxx",true) >= 0 ? max(get_pcvar_num(p_Price),0) : -1

// a player asks the recruiter of a side (1 the Republic, 2 the Insurrection) for one. He is told how it went; 1 when he has it. It is paid from the wallet, then from the bank
public H9Turret_Buy(id,office)
{
	new cost = H9Turret_Price()
	if(cost < 0)
	{
		ARP_ClientPrint(id,"Turrets are not sold now.")
		return 0
	}
	if(side_of(id) != office)
	{
		ARP_ClientPrint(id,"Faction turrets are for members. Join first.")
		h9vgui_notice(id,"arp.recruit",H9V_NOTICE_BANNER,"Faction turrets are for members. Join first.",4.0,0.5,255,190,120,-1.0,0.45)
		return 0
	}

	new wallet = ARP_GetUserWallet(id),bank = ARP_GetUserBank(id),cash = min(cost,max(wallet,0))
	if(cost - cash > max(bank,0))
	{
		ARP_ClientPrint(id,"You do not have the $%d that it costs.",cost)
		return 0
	}
	if(ARP_InvRoom(id,g_Item,1) < 1)
	{
		ARP_ClientPrint(id,"Your inventory is full.")
		return 0
	}

	ARP_SetUserItemNum(id,g_Item,ARP_GetUserItemNum(id,g_Item) + 1)
	if(cash)
		ARP_SetUserWallet(id,wallet - cash)
	if(cost > cash)
		ARP_SetUserBank(id,bank - (cost - cash))

	ARP_ClientPrint(id,"You have purchased a %s. Use it to set it down; the use key on it or .pickup packs it up again.",TU_NAME)

	return 1
}
