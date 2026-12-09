#include <amxmodx>
#include <amxmisc>
#include <ApolloRP>
#include <ApolloRP_Items>
#include <ApolloRP_Jobs>
#include <ApolloRP_H9Teams>

// H9: ARP_H9Stories -- what msscript's stories (NPCs to talk to, quests) ask of Apollo RP and do with its items. arp_h9_stories 1; 0 and every answer is no.
//
// arp_h9_story_ask <player's number> <what> <count> "<name>", on the server's console; the answer is in arp_h9_story_got at once:
//   job, team, faction   1 when the player's has that name
//   count                how many of the item he has
//   take, give           how many were taken or given: never more than he has, or than his inventory has room for
// Names are compared in small letters, with everything that is no letter and no digit as an underscore. Adventure gear is not this plugin's: msscript has it itself.

new p_On
new p_Got

new Trie:g_Item                          // a name as it is compared: the item's number, so far as one was asked for

public plugin_init()
{
	register_plugin("ARP - H9 Stories","1.0","HAVOC 9")
	p_On = register_cvar("arp_h9_stories","0")
	p_Got = register_cvar("arp_h9_story_got","0",FCVAR_SPONLY)
	register_srvcmd("arp_h9_story_ask","CmdAsk")
	g_Item = TrieCreate()
}

stock plain(text[])
{
	for(new i;text[i];i++)
	{
		if('A' <= text[i] <= 'Z')
			text[i] += 'a' - 'A'
		else if(!('a' <= text[i] <= 'z') && !('0' <= text[i] <= '9'))
			text[i] = '_'
	}
}

stock bool:is_item(item,const name[])
{
	new has[33]
	if(!ARP_ValidItemId(item) || ARP_GetItemKey(item,has,charsmax(has)))
		return false

	plain(has)
	return bool:equal(has,name)
}

stock item_of(const name[])
{
	new item
	if(TrieGetCell(g_Item,name,item) && is_item(item,name))
		return item

	for(item = 1;ARP_ValidItemId(item);item++)
	{
		if(is_item(item,name))
		{
			TrieSetCell(g_Item,name,item)
			return item
		}
	}

	return 0
}

public CmdAsk()
{
	set_pcvar_num(p_Got,get_pcvar_num(p_On) > 0 ? answer() : 0)
	return PLUGIN_HANDLED
}

answer()
{
	new text[12],what[12],name[49],has[49]
	read_argv(1,text,charsmax(text))
	new id = str_to_num(text)
	read_argv(2,what,charsmax(what))
	read_argv(3,text,charsmax(text))
	new count = str_to_num(text)
	read_argv(4,name,charsmax(name))
	plain(name)

	if(id < 1 || id > MAX_PLAYERS || !name[0] || !is_user_connected(id) || !ARP_PlayerReady(id))
		return 0

	if(equal(what,"job") || equal(what,"team") || equal(what,"faction"))
	{
		if(what[0] == 'j')
		{
			new job = ARP_GetUserJobId(id)
			if(ARP_ValidJobId(job))
				ARP_GetJobName(job,has,charsmax(has))
		}
		else if(what[0] == 't')
			ARP_H9_TeamName(ARP_H9_TeamOf(id),has,charsmax(has))
		else if(ARP_H9_FactionOf(id))
			ARP_H9_FactionTitle(ARP_H9_FactionOf(id),has,charsmax(has))

		plain(has)
		return has[0] && equal(has,name) ? 1 : 0
	}

	new item = item_of(name)
	if(!item)
		return 0

	new old = ARP_GetUserItemNum(id,item)
	if(equal(what,"count"))
		return max(old,0)

	if(count < 1)
		return 0

	if(equal(what,"take"))
	{
		count = min(count,old)
		if(count > 0)
			ARP_SetUserItemNum(id,item,old - count)
	}
	else if(equal(what,"give"))
	{
		count = min(count,ARP_InvRoom(id,item,count))
		if(count > 0)
			ARP_SetUserItemNum(id,item,old + count)
	}
	else
		return 0

	// what the inventory made of it
	new now = ARP_GetUserItemNum(id,item)
	return max(what[0] == 't' ? old - now : now - old,0)
}
