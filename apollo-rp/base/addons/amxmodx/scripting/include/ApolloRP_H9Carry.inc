/*
 * ApolloRP_H9Carry.inc -- H9: what ARP_H9Carry (carry weight, docs\ARP_CARRY.txt) tells other plugins.
 *
 * A player carries what his items and the guns in his hands weigh (configs\arp\weights.ini), and can carry so much (arp_h9_carry_base and what raises it).
 * ARP_Inventory asks how much more of an item fits his load wherever it asks how much fits his cells (ARP_InvRoom and its own takes, trades and crafting), so
 * a plugin that asks ARP_InvRoom before it charges for an item needs nothing more: a refusal of the weight is the same "no room" as a full inventory.
 *
 * Every call is by callfunc into ARP_H9Carry.amxx (a plugin that runs without it is answered as if nothing weighed anything):
 *   public H9Carry_Room(id, item, qty)   how many of qty of the item his load still takes (qty: no limit, the carry is off, he is skipped: a mech's pilot,
 *                                        in a vehicle or dead)
 *   public H9Carry_Weight(item, num)     what num of the item weigh, in grams (0 with the carry off)
 *   public H9Carry_Free(id)              his capacity less his load, in grams (below 0: he carries more than he can); H9CARRY_NOLIMIT with no limit
 *   public H9Carry_Load(id)              his load in thousandths of his capacity (1000 is full); 0 with no limit
 *   public H9Carry_Cut(id)               1 when the last H9Carry_Room for him, in this frame, gave less than was asked: the weight refused it
 *
 * h9_full_text below words a refusal after ARP_InvRoom said no: "Too heavy to carry." when the weight refused it, else "Your inventory is full.".
 */

#if defined _ApolloRP_H9Carry_included
	#endinput
#endif

#define _ApolloRP_H9Carry_included

#include <amxmodx>

#define H9CARRY_NOLIMIT 1000000000

// 1 when the weight (ARP_H9Carry) refused the player what ARP_InvRoom was just asked for him, in this frame
stock bool:h9_too_heavy(id)
{
	new plugin = is_plugin_loaded("ARP_H9Carry.amxx",true),t[2],status[16]
	if(plugin < 0)
		return false

	get_plugin(plugin,t,1,t,1,t,1,t,1,status,charsmax(status))
	if((!equal(status,"running") && !equal(status,"debug")) || callfunc_begin("H9Carry_Cut","ARP_H9Carry.amxx") != 1)
		return false

	callfunc_push_int(id)

	return callfunc_end() == 1
}

// the words of a refusal for want of room: the weight's or the cells'
stock h9_full_text(id,out[],len)
	copy(out,len,h9_too_heavy(id) ? "Too heavy to carry." : "Your inventory is full.")
