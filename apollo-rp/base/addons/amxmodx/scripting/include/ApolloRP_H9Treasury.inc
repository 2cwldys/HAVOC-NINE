/*
 * ApolloRP_H9Treasury.inc -- H9: the towns' treasuries and their taxes (docs\ARP_TREASURY.txt).
 *
 * The money of a town is kept by ARP_PropertyTax (the table arp_h9_treasury, one row for each map's property table and town); its consoles, its log, its tax rates and
 * the officers' menus are ARP_H9Treasury's. The other plugins reach them by callfunc, through the stocks below, so that none of them needs the other to be loaded:
 * a plugin that is not there answers "no tax".
 *
 *   ARP_PropertyTax.amxx
 *     H9Tax_Credit(const town[],amount)                  adds to a treasury: the amount, 0 when nothing was added (arp_h9_tax_treasury 0, a full one, the database)
 *     H9Tax_Debit(const town[],amount)                   takes from a treasury in one statement (balance=balance-n WHERE balance>=n): the amount, 0 when it holds less, -1 the database
 *     H9Tax_Balance(const town[])                        what a treasury holds, -1 when it cannot be read
 *     H9Tax_Log(const town[],const who[],const what[],amount)   a line of the treasury's log (H9TR_LOG_TABLE) and of the AMX log
 *
 *   ARP_H9Treasury.amxx
 *     H9Treasury_Rate(const town[],kind)                 the per cent of a kind of tax (H9TR_SALES, H9TR_STALL, H9TR_PAY) that the holder of the town has set; -1: no say
 *                                                        (the treasury is off, the map has no towns, the town is unknown)
 *     H9Treasury_TownAt(const Float:origin[3],property,town[],len)   the town of a salesman: the town of his property, else the town of the nearest console. 1 or 0
 *     H9Treasury_SalesTax(const Float:origin[3],property,town[],len) the two above in one: the sales tax per cent of the salesman's town (0 for none) and the town
 *     H9Treasury_TownName(const town[],out[],len)        a town's name (ARP_Siege's), for a plugin that does not load ARP_Siege's natives
 *     H9Treasury_Credit(const town[],amount,kind)        a tax that was paid goes to the town's treasury: the amount that was added, 0 none
 *     H9Treasury_PayTax(id,amount,town[],len)            the pay tax of an amount of pay: what is withheld, 0 for nothing, and the name of the capital it went to. A member of
 *                                                        a player-made faction pays his faction's, whatever his job; anybody else his side's
 *     H9Treasury_SidePay(side,town[],len)                a side's or faction's pay tax per cent and its capital's name ("" none: no pay tax); -1 while there is no treasury
 *     H9Treasury_RatesMenu(id)                           the officer's page of the tax rates and the capital; 0 when he is no officer of a town (he is told)
 *     H9Treasury_Officer(id)                             the side whose rates he sets (a menu offers him the row), 0 none: an officer line of the Republic or the Insurrection
 *                                                        (ARP_H9Ranks), a faction's leader or a rank with FACTION_TOWN, the claimant of a town the Proletarians hold
 *     H9Treasury_Back(id,amount,const town[])            ARP_H9Factions, the central books: money of a move with the faction's bank that is in the officer's bank goes to the treasury
 */

#if defined _ApolloRP_H9Treasury_included
	#endinput
#endif
#define _ApolloRP_H9Treasury_included

#include <amxmodx>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>

#define H9TR_SALES 0                 // the tax on a trade with a salesman (ARP_NPCs, the Dock Master of ARP_H9Ships): on top of a price, off a sale
#define H9TR_STALL 1                 // the part of a stall's sale that goes to the town (ARP_H9Stalls)
#define H9TR_PAY   2                 // the part of a paycheck that goes to the capital (ARP_Core)
#define H9TR_KINDS 3

#define H9TR_PLUGIN "ARP_H9Treasury.amxx"
#define H9TR_TAXPLUGIN "ARP_PropertyTax.amxx"
#define H9TR_LOG_TABLE "arp_h9_treaslog"     // (tbl, town, at, who, what, amount): the officers' acts, made by ARP_PropertyTax with its treasury table
#define H9TR_RATE_TABLE "arp_h9_taxrates"    // (tbl, side, sales, stall, pay, capital): the rates each holder set, ARP_H9Treasury's
#define H9TR_TOWN_LEN 8                      // characters of a town's key, as ARP_Siege keeps it

/// The tax of an amount at a per cent: rounded half up, in whole money, worked out without passing the size of a cell (an amount up to 2000000000 and a per cent up to 100).
stock h9_tax_of(amount,pct)
{
	if(amount < 1 || pct < 1)
		return 0

	pct = min(pct,100)

	return (amount / 100) * pct + ((amount % 100) * pct + 50) / 100
}

/// A plugin that is loaded and runs: a callfunc into one that did not load, or that paused itself, would end the caller's function.
stock bool:h9_plugin_runs(const file[])
{
	new plugin = is_plugin_loaded(file,true),t[2],status[16]

	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))

	return bool:(equal(status,"running") || equal(status,"debug"))
}

/// Whether he is an officer of the holder of a town: the one rule of the seizure of a property (ARP_PropertyTax) and of the treasury's console (ARP_H9Treasury).
/// The Republic and the Insurrection: his job is one of that side's "officer" lines of ranks.ini (ARP_H9Ranks, H9Rank_OfficerLine), never a rank a recruiter gives.
/// The Proletarians: the town's claimant, while he is on their side. A player-made faction: its leader and the ranks with the right "Leader's rooms in our towns" (FACTION_TOWN).
stock bool:h9_town_officer(id,holder,const town[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return false

	if(holder == ARP_H9_HOLDER_MSR || holder == ARP_H9_HOLDER_INS)
	{
		if(!h9_plugin_runs("ARP_H9Ranks.amxx") || callfunc_begin("H9Rank_OfficerLine","ARP_H9Ranks.amxx") != 1)
			return false

		callfunc_push_int(id)

		return callfunc_end() == holder
	}

	if(holder == ARP_H9_HOLDER_PRO)
		return ARP_H9_TownClaimantId(town) == id && ARP_H9_SideOf(id) == ARP_H9_HOLDER_PRO

	if(holder > ARP_H9_SIDE_BASE)
		return ARP_H9_FactionOf(id) == holder - ARP_H9_SIDE_BASE && (ARP_H9_FactionRights(id) & FACTION_TOWN) != 0

	return false
}

/// Who holds a town, as a line names it: "the Middle Sea Republic", "the Insurrection", "the Proletarians", or a player-made faction's title. Printable ASCII, no "%".
stock h9_holder_name(holder,out[],len)
{
	new raw[64],n

	raw[0] = 0

	if(holder > ARP_H9_SIDE_BASE)
	{
		if(!ARP_H9_FactionTitle(holder - ARP_H9_SIDE_BASE,raw,charsmax(raw)))
			copy(raw,charsmax(raw),"a faction")
	}
	else
	{
		new team[48]

		if(ARP_H9_TeamName(holder,team,charsmax(team)))
			formatex(raw,charsmax(raw),"the %s",team)
		else
			copy(raw,charsmax(raw),"the town's holder")
	}

	for(new i;raw[i] && n < len;i++)
		out[n++] = (raw[i] < 32 || raw[i] > 126 || raw[i] == '%') ? '?' : raw[i]

	out[n] = 0
}

/// A salesman's sales tax: the per cent (0 for none) and the town it goes to. origin: where he stands; property: his property (ARP_GetNpcProperty), 0 for none.
stock h9_treasury_sales(const Float:origin[3],property,town[],len)
{
	town[0] = 0

	if(!h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_SalesTax",H9TR_PLUGIN) != 1)
		return 0

	new Float:at[3]
	at[0] = origin[0]
	at[1] = origin[1]
	at[2] = origin[2]

	callfunc_push_array(_:at,3,false)
	callfunc_push_int(property)
	callfunc_push_str(town,true)
	callfunc_push_int(len)

	return max(callfunc_end(),0)
}

/// A tax that was paid goes to the town's treasury: the amount that was added, 0 when none was (the money then leaves the game, which the treasury's log says).
stock h9_treasury_credit(const town[],amount,kind)
{
	if(amount < 1 || !town[0] || !h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_Credit",H9TR_PLUGIN) != 1)
		return 0

	callfunc_push_str(town,false)
	callfunc_push_int(amount)
	callfunc_push_int(kind)

	return max(callfunc_end(),0)
}

/// The pay tax of a paycheck (ARP_Core): what is withheld of the amount, 0 for nothing, and the town (its name) it went to
stock h9_treasury_pay_tax(id,amount,town[],len)
{
	town[0] = 0

	if(amount < 1 || !h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_PayTax",H9TR_PLUGIN) != 1)
		return 0

	callfunc_push_int(id)
	callfunc_push_int(amount)
	callfunc_push_str(town,true)
	callfunc_push_int(len)

	return clamp(callfunc_end(),0,amount)
}

/// A side's or a player-made faction's (ARP_H9_SIDE_BASE + its number) pay tax: the per cent, and the name of its capital in town[] ("" for none: then no pay tax is taken);
/// -1 when there is no treasury (ARP_H9Treasury not loaded or off, the map has no towns)
stock h9_treasury_side_pay(side,town[],len)
{
	town[0] = 0

	if(side < 1 || !h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_SidePay",H9TR_PLUGIN) != 1)
		return -1

	callfunc_push_int(side)
	callfunc_push_str(town,true)
	callfunc_push_int(len)

	return callfunc_end()
}

/// A town's name by its key, through ARP_H9Treasury (a plugin that does not load ARP_Siege's natives itself); the key when it cannot say
stock h9_treasury_town_name(const town[],out[],len)
{
	copy(out,len,town)

	if(!town[0] || !h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_TownName",H9TR_PLUGIN) != 1)
		return

	callfunc_push_str(town,false)
	callfunc_push_str(out,true)
	callfunc_push_int(len)
	callfunc_end()
}

/// The per cent of a kind of tax in a town, -1 when the treasury has no say there (ARP_H9Treasury not loaded or off, the map has no towns)
stock h9_treasury_rate(const town[],kind)
{
	if(!town[0] || !h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_Rate",H9TR_PLUGIN) != 1)
		return -1

	callfunc_push_str(town,false)
	callfunc_push_int(kind)

	return callfunc_end()
}

/// The officer's page of the tax rates and the capital (a row of a faction's or an officer's menu): 1 when it is up, 0 when not (he was told why)
stock h9_treasury_rates_menu(id)
{
	if(!h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_RatesMenu",H9TR_PLUGIN) != 1)
		return 0

	callfunc_push_int(id)

	return callfunc_end()
}

/// Whether a menu offers him "Town taxes and treasury": the side whose tax rates he sets (1 to 3, or ARP_H9_SIDE_BASE + a faction), 0 for none
stock h9_treasury_officer(id)
{
	if(!h9_plugin_runs(H9TR_PLUGIN) || callfunc_begin("H9Treasury_Officer",H9TR_PLUGIN) != 1)
		return 0

	callfunc_push_int(id)

	return max(callfunc_end(),0)
}
