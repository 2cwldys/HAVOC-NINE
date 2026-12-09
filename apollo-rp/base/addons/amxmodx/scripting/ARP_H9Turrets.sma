#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_Player>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Cfg>

// H9: ARP_H9Turrets -- a faction's sentry turret (arp_h9_turrets 1). The Republic's and the Insurrection's recruiters sell one to their members for arp_h9_turret_price;
// using the item sets it down before the player, and .pickup (ts_matchmode) packs it up again while he looks at it. The turret is ts_matchmode's sentry turret
// (TSM_RpTurretPlace), blue for the Republic and red for the Insurrection.
//
// THE ITEM stays in the inventory while its turret stands: a player has as many turrets standing as he has items at most, so a turret goes when its item is sold, given
// away or dropped (checked each second, TSM_RpTurretTrim), and when he leaves the server (the item stays his). A destroyed turret takes one item with it (H9Turret_Lost).
//
// WHOM IT FIRES AT (H9Turret_Foe): the other of the two sides; a side at war with its own (ARP_H9Factions' relations); a player its side wants on sight (ARP_H9Wanted's
// H9Law_OnSight), whatever team he is on, its own included; and the monsters (ts_matchmode). Never its own side otherwise, and nobody of its side hurts it.
//
// OTHER PLUGINS: ARP_NPCs calls H9Turret_Price and H9Turret_Buy for the recruiters' sale; ts_matchmode calls H9Turret_Side, H9Turret_Foe and H9Turret_Lost.

#define TU_NAME "Faction Turret"
#define TU_DESC "A sentry turret for your faction. Use it to set it down; .pickup packs it up."
#define TU_BEAT 1.0

new p_On
new p_Price
new g_Item

public plugin_init()
{
	register_plugin("ARP - H9 Turrets","1.0","HAVOC 9")

	// 1: the recruiters of the Republic and the Insurrection sell faction turrets to their members. 0: none are sold or set down (stock ARP)
	p_On = register_cvar("arp_h9_turrets","0")
	p_Price = register_cvar("arp_h9_turret_price","10000")

	set_task(TU_BEAT,"Tick",_,_,_,"b")
}

public ARP_Init()
	ARP_RegisterPlugin("H9 Turrets","1.0","HAVOC 9","Faction sentry turrets")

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
	if(standing >= ARP_GetUserItemNum(id,item))
	{
		ARP_ClientPrint(id,"Every turret you carry is set down already. .pickup, or the use key on one, packs it up.")
		return
	}

	tsm_call("TSM_RpTurretPlace",id,side)
}

// a player has no more turrets standing than items
public Tick()
{
	if(!g_Item)
		return

	new players[MAX_PLAYERS],num,id,have,standing
	get_players(players,num)
	for(new i;i < num;i++)
	{
		id = players[i]
		standing = tsm_call("TSM_RpTurretCount",id,0)
		if(standing <= 0)
			continue

		have = get_pcvar_num(p_On) ? max(ARP_GetUserItemNum(id,g_Item),0) : 0
		if(standing > have && tsm_call("TSM_RpTurretTrim",id,have) > 0 && is_user_connected(id) && !is_user_bot(id))
			ARP_ClientPrint(id,"A turret of yours is gone with its item.")
	}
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

// its owner's turret was destroyed: one item goes with it
public H9Turret_Lost(id,unused)
{
	#pragma unused unused
	if(!g_Item || id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return 0

	new have = ARP_GetUserItemNum(id,g_Item)
	if(have > 0)
		ARP_SetUserItemNum(id,g_Item,have - 1)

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

	ARP_ClientPrint(id,"You have purchased a %s. Use it to set it down; .pickup packs it up again.",TU_NAME)

	return 1
}
