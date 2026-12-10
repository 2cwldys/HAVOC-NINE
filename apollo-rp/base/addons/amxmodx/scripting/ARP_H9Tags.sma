#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>
#include <ApolloRP_VGui>
#include <ApolloRP_H9Ctx>
#include <ApolloRP_H9Teams>

// H9: ARP_H9Tags -- players tagged to a leader go with him (docs\ARP_TAGS.txt; arp_h9_tags).
//
// THE TAG. The use key on a player (ARP_H9Ctx's menu) has "Tag to go with you". The other player is asked in a window ("X asks you to go with them") and
// says yes or no; with yes he is tagged to the one who asked: that one is the leader, and he and every other player tagged to the leader are a group. A
// group has at most arp_h9_tags_max players tagged to its leader. Somebody tagged to a leader tags nobody himself, and a leader is tagged to nobody.
//
// HOSTILE SIDES never go together: the Middle Sea Republic and the Insurrection, and two sides at war (player-made factions too, ARP_H9_Relation).
//
// UNTAG, from either side and with no question asked: the leader has "Untag" on a player tagged to him, and that player "Untag yourself" on the leader.
// A player who leaves the server is untagged, and the players tagged to him when he led.
//
// WHERE THEY GO WITH HIM. Through the gate of a city (ARP_H9Gate: the map he picks, or Join random), by a ship's transporter, and through the exits of an
// adventure (a map change in his own game takes everybody there anyway). The plugins that send people ask H9Tags_LeaderOf(player) for each player.
//
// AFTER A MAP CHANGE the groups come back: they are kept in data\arp_h9_tags.txt by the characters' keys for TAGS_KEEP seconds, and taken up again as
// those players come back in.
//
// THE ARROW. A small purple arrow over the head of every player tagged to a leader, seen by the others of his group (ARP_FactionMarks draws it, over
// whatever else is over that head; sprites/h9_tag.spr, modelling\arpicons\make_tag_sprite.py).
//
// Cvars: arp_h9_tags 0 (stock Apollo RP: no tags; arp.cfg ships 1), arp_h9_tags_max 7 (8 with the leader), arp_h9_tags_ask 30 (seconds the question waits).
//
// For other plugins (callfunc, "ARP_H9Tags.amxx"):
//   H9Tags_LeaderOf(id)        the leader he is tagged to, 0 for none
//   H9Tags_Count(leader)       how many are tagged to him
//   H9Tags_Untag(id)           he is untagged (he went somewhere his leader did not)

#define TAGS_KEEP 600            // seconds a group is kept over a map change
#define TAGS_TASK 48400
#define TAGS_FILE "arp_h9_tags.txt"

new p_On
new p_Max
new p_Ask

new g_Lead[MAX_PLAYERS + 1]                  // the leader he is tagged to, 0 for none
new g_Asker[MAX_PLAYERS + 1]                 // who asks him now, 0 for nobody
new Float:g_AskTill[MAX_PLAYERS + 1]
new g_AskedBy[MAX_PLAYERS + 1]               // the userid of the asker, so a new player in that slot answers nothing
new g_TagKey[MAX_PLAYERS + 1][36]               // his character's key, once he is in play
new Array:g_KeepWho                          // after a map change: the key of somebody tagged,
new Array:g_KeepLead                         // the key of his leader,
new Array:g_KeepAt                           // and when it was written
new const g_MenuName[] = "ARP_H9Tags_Ask"

public plugin_natives()
	set_native_filter("ARP_H9CtxFilter")

public plugin_precache()
	arpvgui_precache()

public plugin_init()
{
	register_plugin("ARP - H9 Tags","1.0","HAVOC 9")
	arpvgui_init("arptags")

	p_On = register_cvar("arp_h9_tags","0")
	p_Max = register_cvar("arp_h9_tags_max","7")
	p_Ask = register_cvar("arp_h9_tags_ask","30")

	register_menucmd(register_menuid(g_MenuName),MENU_KEY_1|MENU_KEY_2,"AskKey")

	g_KeepWho = ArrayCreate(36)
	g_KeepLead = ArrayCreate(36)
	g_KeepAt = ArrayCreate(1)
	keep_load()
	set_task(1.0,"TagsTick",TAGS_TASK,_,_,"b")
}

public ARP_Init()
{
	ARP_RegisterPlugin("H9 Tags",ARP_VERSION,"H9","Players tagged to a leader go with him through gates and transporters")
	ARP_RegisterEvent("Player_Ready","EventReady")
}

public plugin_end()
	keep_save()

bool:tags_on()
	return get_pcvar_num(p_On) > 0

say(id,const fmt[],any:...)
{
	static text[192]
	new len = copy(text,charsmax(text),"[ARP] ")
	vformat(text[len],charsmax(text) - len,fmt,3)
	for(new i;text[i];i++)
		if(text[i] == '%')
			text[i] = '?'
	client_print(id,print_chat,"%s",text)
}

// ---------------------------------------------------------------------------------------------------------------------- for other plugins

public H9Tags_LeaderOf(id)
{
	if(id < 1 || id > MAX_PLAYERS || !tags_on())
		return 0

	new lead = g_Lead[id]
	return lead && is_user_connected(lead) ? lead : 0
}

public H9Tags_Count(leader)
{
	new n
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Lead[p] == leader && leader)
			n++
	return n
}

public H9Tags_Untag(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
		g_Lead[id] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- the menu of the use key

// The Middle Sea Republic and the Insurrection, or two sides at war
bool:hostile(a,b)
{
	new x = ARP_H9_SideOf(a),y = ARP_H9_SideOf(b)
	if(!x || !y || x == y)
		return false
	if((x == ARP_H9_TEAM_MSR && y == ARP_H9_TEAM_INSURRECTION) || (x == ARP_H9_TEAM_INSURRECTION && y == ARP_H9_TEAM_MSR))
		return true
	return ARP_H9_Relation(x,y) == H9_REL_WAR
}

public ARP_H9CtxBuild(id,target)
{
	if(!tags_on() || id < 1 || id > MAX_PLAYERS || target < 1 || target > MAX_PLAYERS || is_user_bot(target) || is_user_bot(id))
		return

	if(g_Lead[target] == id)
	{
		ARP_H9CtxAdd("Untag","CtxUntag",true,"Leaves your group")
		return
	}
	if(g_Lead[id] == target)
	{
		ARP_H9CtxAdd("Untag yourself","CtxLeave",true,"Leave this group")
		return
	}

	new why[34]
	if(hostile(id,target))
		copy(why,charsmax(why),"Hostile sides")
	else if(g_Lead[id])
		copy(why,charsmax(why),"You are tagged to another")
	else if(g_Lead[target])
		copy(why,charsmax(why),"Tagged to another")
	else if(H9Tags_Count(target))
		copy(why,charsmax(why),"Leads a group")
	else if(H9Tags_Count(id) >= max(1,get_pcvar_num(p_Max)))
		copy(why,charsmax(why),"Your group is full")
	else if(g_Asker[target] == id && get_gametime() < g_AskTill[target])
		copy(why,charsmax(why),"Asked, waiting")

	if(why[0])
		ARP_H9CtxAdd("Tag to go with you","CtxTag",false,why)
	else
		ARP_H9CtxAdd("Tag to go with you","CtxTag",true,"Gates and transporters")
}

public CtxTag(id,target)
{
	if(!tags_on() || !is_user_connected(target) || g_Lead[id] || g_Lead[target] || H9Tags_Count(target) || H9Tags_Count(id) >= max(1,get_pcvar_num(p_Max)) || hostile(id,target))
		return

	new wait = clamp(get_pcvar_num(p_Ask),5,120),name[33],text[256]
	g_Asker[target] = id
	g_AskedBy[target] = get_user_userid(id)
	g_AskTill[target] = get_gametime() + float(wait)

	get_user_name(id,name,charsmax(name))
	formatex(text,charsmax(text),"\yTag along^n^n\w%s asks you to go with them:^nthrough gates, by transporter, and through^nthe exits of an adventure.^n^n\y1. \wGo with %s^n\y2. \wNo",name,name)
	arpvgui_show_menu(target,MENU_KEY_1|MENU_KEY_2,text,wait,g_MenuName,"arptags.ask","Tag along")

	get_user_name(target,name,charsmax(name))
	say(id,"You asked %s to go with you.",name)
}

public AskKey(id,key)
{
	new by = g_Asker[id]
	g_Asker[id] = 0
	if(!tags_on() || !by || !is_user_connected(by) || get_user_userid(by) != g_AskedBy[id] || get_gametime() > g_AskTill[id])
		return PLUGIN_HANDLED

	new name[33],other[33]
	get_user_name(id,name,charsmax(name))
	get_user_name(by,other,charsmax(other))

	if(key != 0)
	{
		say(by,"%s will not go with you.",name)
		return PLUGIN_HANDLED
	}
	if(g_Lead[id] || g_Lead[by] || H9Tags_Count(id) || H9Tags_Count(by) >= max(1,get_pcvar_num(p_Max)) || hostile(id,by))
	{
		say(id,"That group cannot take you now.")
		return PLUGIN_HANDLED
	}

	tag(id,by)
	say(id,"You go with %s now. Untag yourself with the use key on them.",other)
	say(by,"%s goes with you now.",name)

	return PLUGIN_HANDLED
}

public CtxUntag(id,target)
{
	if(g_Lead[target] != id)
		return

	untag(target)
	new name[33]
	get_user_name(id,name,charsmax(name))
	say(target,"%s untagged you: you no longer go with them.",name)
	get_user_name(target,name,charsmax(name))
	say(id,"%s no longer goes with you.",name)
}

public CtxLeave(id,target)
{
	if(g_Lead[id] != target)
		return

	untag(id)
	new name[33]
	get_user_name(target,name,charsmax(name))
	say(id,"You no longer go with %s.",name)
	get_user_name(id,name,charsmax(name))
	say(target,"%s untagged themselves and no longer goes with you.",name)
}

tag(id,lead)
{
	g_Lead[id] = lead
	keep_drop(g_TagKey[id])
}

untag(id)
{
	g_Lead[id] = 0
	keep_drop(g_TagKey[id])
}

// ---------------------------------------------------------------------------------------------------------------------- who comes and goes

public client_putinserver(id)
{
	g_Lead[id] = 0
	g_Asker[id] = 0
	g_TagKey[id][0] = 0
}

public client_disconnected(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	new name[33]
	get_user_name(id,name,charsmax(name))
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(g_Lead[p] != id)
			continue
		g_Lead[p] = 0
		if(is_user_connected(p))
			say(p,"%s left: you no longer go with them.",name)
	}
	if(g_Lead[id] && is_user_connected(g_Lead[id]))
		say(g_Lead[id],"%s left and no longer goes with you.",name)

	g_Lead[id] = 0
	g_Asker[id] = 0
	g_TagKey[id][0] = 0
}

// He is in play: his key is known, and a group he was in before the map changed comes back
public EventReady(const name[],const data[],len)
{
	#pragma unused name,len

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return PLUGIN_CONTINUE

	ARP_GetUserKey(id,g_TagKey[id],charsmax(g_TagKey[]))
	if(!g_TagKey[id][0] || !tags_on())
		return PLUGIN_CONTINUE

	keep_rejoin()
	return PLUGIN_CONTINUE
}

// The groups that were kept, of the players who are here again on both ends
keep_rejoin()
{
	new who[36],lead[36],now = get_systime()
	for(new i = ArraySize(g_KeepWho) - 1;i >= 0;i--)
	{
		if(ArrayGetCell(g_KeepAt,i) + TAGS_KEEP < now)
		{
			keep_delete(i)
			continue
		}
		ArrayGetString(g_KeepWho,i,who,charsmax(who))
		ArrayGetString(g_KeepLead,i,lead,charsmax(lead))
		new a = key_player(who),b = key_player(lead)
		if(!a || !b || a == b || g_Lead[a] || g_Lead[b])
			continue
		g_Lead[a] = b
		keep_delete(i)
		new name[33]
		get_user_name(b,name,charsmax(name))
		say(a,"You still go with %s.",name)
	}
}

key_player(const key[])
{
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_TagKey[p][0] && equal(g_TagKey[p],key) && is_user_connected(p))
			return p
	return 0
}

public TagsTick()
{
	// a leader who stopped being one, or a group of a switch that went off
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(!g_Lead[p])
			continue
		if(!tags_on() || !is_user_connected(p) || !is_user_connected(g_Lead[p]))
			g_Lead[p] = 0
		else if(hostile(p,g_Lead[p]))
		{
			new name[33]
			get_user_name(g_Lead[p],name,charsmax(name))
			say(p,"Your side is hostile to %s now: you no longer go with them.",name)
			get_user_name(p,name,charsmax(name))
			say(g_Lead[p],"%s is on a hostile side now and no longer goes with you.",name)
			untag(p)
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the file

keep_path(out[],len)
{
	get_datadir(out,len)
	add(out,len,"/")
	add(out,len,TAGS_FILE)
}

keep_load()
{
	new path[128],line[128],who[36],lead[36],when[16]
	keep_path(path,charsmax(path))
	new f = fopen(path,"rt")
	if(!f)
		return

	new now = get_systime()
	while(fgets(f,line,charsmax(line)))
	{
		trim(line)
		if(!line[0])
			continue
		parse(line,who,charsmax(who),lead,charsmax(lead),when,charsmax(when))
		new at = str_to_num(when)
		if(!who[0] || !lead[0] || at + TAGS_KEEP < now)
			continue
		ArrayPushString(g_KeepWho,who)
		ArrayPushString(g_KeepLead,lead)
		ArrayPushCell(g_KeepAt,at)
	}
	fclose(f)
}

// at the map's end: every group of players in play, with those still kept from before
keep_save()
{
	new now = get_systime()
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		new lead = g_Lead[p]
		if(!lead || !g_TagKey[p][0] || !g_TagKey[lead][0])
			continue
		keep_drop(g_TagKey[p])
		ArrayPushString(g_KeepWho,g_TagKey[p])
		ArrayPushString(g_KeepLead,g_TagKey[lead])
		ArrayPushCell(g_KeepAt,now)
	}

	new path[128],who[36],lead[36]
	keep_path(path,charsmax(path))
	new f = fopen(path,"wt")
	if(!f)
		return
	for(new i,n = ArraySize(g_KeepWho);i < n;i++)
	{
		if(ArrayGetCell(g_KeepAt,i) + TAGS_KEEP < now)
			continue
		ArrayGetString(g_KeepWho,i,who,charsmax(who))
		ArrayGetString(g_KeepLead,i,lead,charsmax(lead))
		fprintf(f,"^"%s^" ^"%s^" %d^n",who,lead,ArrayGetCell(g_KeepAt,i))
	}
	fclose(f)
}

keep_drop(const key[])
{
	if(!key[0] || !g_KeepWho)
		return
	new have[36]
	for(new i = ArraySize(g_KeepWho) - 1;i >= 0;i--)
	{
		ArrayGetString(g_KeepWho,i,have,charsmax(have))
		if(equal(have,key))
			keep_delete(i)
	}
}

keep_delete(i)
{
	ArrayDeleteItem(g_KeepWho,i)
	ArrayDeleteItem(g_KeepLead,i)
	ArrayDeleteItem(g_KeepAt,i)
}
