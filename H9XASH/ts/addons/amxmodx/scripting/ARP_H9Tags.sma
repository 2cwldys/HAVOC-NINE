#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Cfg>
#include <h9_uinfo> // h9_look_on: his game has h9_customvgui on
#define ARPVGUI_PAGED
#include <ApolloRP_VGui>
#include <ApolloRP_H9Ctx>
#include <ApolloRP_H9Teams>
#include <ApolloRP_Chat>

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
// THE SQUAD. For a central character (ARP_H9Central, a key "c" and a number) the group is a squad of havoc9.org's (arpsquads.js): it lasts while its
// members are logged off and goes with them from server to server, so nobody is tagged again. Tagging is "join my squad", Untag and Untag yourself
// are "send away" and "leave". /squad, and Squad in /menu, open its window: every member by his character's name, the leader marked, where he is
// (here with his health, on another server, logged off), Invite my crew while you stand in a ship of yours, Untag all (the leader) or Leave squad.
// The leader picks a member to send him away or to hand him the lead. Without central characters the group is this server's, as above.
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
//
// For the game: each player's group number here (H9Tags_GroupOf, 0 none) in his physics key h9grp, once a second when it changed; the
// game's grenade never hurts a player of the thrower's group (reTS h9_quickthrow.cpp).

#define TAGS_KEEP 600            // seconds a group is kept over a map change
#define SQ_MAX 8                 // a squad with its leader (arpsquads.js)
#define TAGS_TASK 48400
#define TAGS_FILE "arp_h9_tags.txt"

new p_On
new p_Max
new p_Ask

new g_Lead[MAX_PLAYERS + 1]                  // the leader he is tagged to, 0 for none
new g_Asker[MAX_PLAYERS + 1]                 // who asks him now, 0 for nobody
new Float:g_AskTill[MAX_PLAYERS + 1]
new g_AskedBy[MAX_PLAYERS + 1]               // the userid of the asker, so a new player in that slot answers nothing
new g_TagKey[MAX_PLAYERS + 1][36]               // his character's key, once he is in play: a central one's member, "c<number>" (H9Tags_Ready)
new Array:g_KeepWho                          // after a map change: the key of somebody tagged,
new Array:g_KeepLead                         // the key of his leader,
new Array:g_KeepAt                           // and when it was written
new const g_MenuName[] = "ARP_H9Tags_Ask"

// the squad of a central character as havoc9.org last said it
new g_SqLeader[MAX_PLAYERS + 1][24]          // its leader, "" none
new g_SqNum[MAX_PLAYERS + 1]
new g_SqMember[MAX_PLAYERS + 1][SQ_MAX][24]
new g_SqName[MAX_PLAYERS + 1][SQ_MAX][33]
new g_SqWhere[MAX_PLAYERS + 1][SQ_MAX][40]   // "" logged off, "here", or the server that holds him
new bool:g_SqShow[MAX_PLAYERS + 1]           // the window opens with the answer
new g_GrpKey[MAX_PLAYERS + 1]                // the group number last put into his physics key h9grp, -1 none put yet
new g_SqOther[MAX_PLAYERS + 1][24]           // the member named in what he asked (send away, lead)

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
	ARP_RegisterEvent("Menu_Display","EventMenu")
	ARP_RegisterChat("/squad","CmdSquad","- your squad: who is in it, and where")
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

// The same on his screen, in a panel of its own; in the chat only for a game that draws no panel (the console keeps it)
pop(id,bool:good,const fmt[],any:...)
{
	static text[160]
	vformat(text,charsmax(text),fmt,4)
	for(new i;text[i];i++)
		if(text[i] == '%')
			text[i] = '?'
	if(good)
		h9vgui_notice(id,"arptags.note",H9V_NOTICE_BANNER,text,5.0,0.5,200,160,255,-1.0,0.3)
	else
		h9vgui_notice(id,"arptags.note",H9V_NOTICE_BANNER,text,5.0,0.5,255,200,120,-1.0,0.3)
	if(h9vgui_supported(id) && h9_look_on(id))
		client_print(id,print_console,"[ARP] %s",text)
	else
		say(id,"%s",text)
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

// ARP_H9Ships: whether he is in the same squad as that member (a ship's owner, not he himself). A ship's guests are its owner's squad
public H9Tags_InSquad(id,const owner[])
{
	// a key of this server's database has "H9:" before a central character's member
	new member[36]
	copy(member,charsmax(member),owner[equal(owner,"H9:",3) ? 3 : 0])
	if(id < 1 || id > MAX_PLAYERS || !tags_on() || !member[0] || equal(member,g_TagKey[id]))
		return 0
	if(sq_on(id))
		return sq_has(id,member) ? 1 : 0
	// this server's group: the owner plays here, and one leads the other or both go with the same leader
	new p = key_player(member)
	if(!p)
		return 0
	return (g_Lead[id] == p || g_Lead[p] == id || (g_Lead[id] && g_Lead[id] == g_Lead[p])) ? 1 : 0
}

// ARP_FactionMarks: the group he is in here, as a number every member of it here shares (the lowest player slot of it here),
// 0 for none: the squad's members see each other's arrows whether or not its leader plays here
public H9Tags_GroupOf(id)
{
	if(id < 1 || id > MAX_PLAYERS || !tags_on() || !is_user_connected(id))
		return 0
	if(sq_on(id))
	{
		if(g_SqNum[id] < 2)
			return 0
		for(new p = 1;p <= MAX_PLAYERS;p++)
			if(is_user_connected(p) && (p == id || sq_has(id,g_TagKey[p])))
				return p
		return 0
	}
	new lead = g_Lead[id] ? g_Lead[id] : (H9Tags_Count(id) ? id : 0)
	if(!lead)
		return 0
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(is_user_connected(p) && (p == lead || g_Lead[p] == lead))
			return p
	return 0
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
	if(!tags_on() || id < 1 || id > MAX_PLAYERS || target < 1 || target > MAX_PLAYERS || is_user_bot(id))
		return
	// a bot cannot answer the question: the entry is there, greyed, so it is never missing without a word
	if(is_user_bot(target))
	{
		ARP_H9CtxAdd("Tag to go with you","CtxTag",false,"Not for bots")
		return
	}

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
	else if(sq_on(id) && g_SqNum[target] && !sq_has(id,g_TagKey[target]))
		copy(why,charsmax(why),"In a squad")
	else if(sq_on(id) && g_SqNum[id] && !equal(g_SqLeader[id],g_TagKey[id]))
		copy(why,charsmax(why),"Only your leader tags")
	else if(sq_on(id) && g_SqNum[id] >= SQ_MAX)
		copy(why,charsmax(why),"Your squad is full")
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
	client_cmd(target,"spk ^"buttons/blip1.wav^"")

	get_user_name(target,name,charsmax(name))
	pop(id,true,"You asked %s to go with you",name)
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
		pop(by,false,"%s will not go with you",name)
		return PLUGIN_HANDLED
	}
	if(g_Lead[id] || g_Lead[by] || H9Tags_Count(id) || H9Tags_Count(by) >= max(1,get_pcvar_num(p_Max)) || hostile(id,by))
	{
		pop(id,false,"That group cannot take you now")
		return PLUGIN_HANDLED
	}

	// a central character joins the squad on havoc9.org; the answer ties them (H9Tags_SquadEnd)
	if(sq_on(id) && sq_on(by))
	{
		sq_ask(id,1,g_TagKey[by])
		return PLUGIN_HANDLED
	}
	tag(id,by)
	pop(id,true,"You go with %s now",other)
	say(id,"Untag yourself with the use key on them.")
	pop(by,true,"%s goes with you now",name)

	return PLUGIN_HANDLED
}

public CtxUntag(id,target)
{
	if(g_Lead[target] != id)
		return
	if(sq_on(id))
	{
		copy(g_SqOther[id],charsmax(g_SqOther[]),g_TagKey[target])
		sq_ask(id,3,g_TagKey[target])
		return
	}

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
	if(sq_on(id))
	{
		sq_ask(id,2,"")
		return
	}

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
	g_GrpKey[id] = -1
	g_Lead[id] = 0
	g_Asker[id] = 0
	g_TagKey[id][0] = 0
	sq_clear(id)
}

public client_disconnected(id)
{
	if(id < 1 || id > MAX_PLAYERS)
		return

	// a squad stays on havoc9.org while its members are away; only who goes with whom on this server ends
	new name[33],bool:squad = sq_on(id)
	get_user_name(id,name,charsmax(name))
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(g_Lead[p] != id)
			continue
		g_Lead[p] = 0
		if(is_user_connected(p))
			say(p,squad ? "%s left the server: your squad goes on." : "%s left: you no longer go with them.",name)
	}
	if(g_Lead[id] && is_user_connected(g_Lead[id]) && !squad)
		say(g_Lead[id],"%s left and no longer goes with you.",name)

	g_Lead[id] = 0
	g_Asker[id] = 0
	g_TagKey[id][0] = 0
	sq_clear(id)
}

// He is in play: his key is known, and a group he was in before the map changed comes back
public EventReady(const name[],const data[],len)
{
	#pragma unused name,len

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id))
		return PLUGIN_CONTINUE

	// a central character comes from ARP_H9Central instead, once havoc9.org has given him to this server (H9Tags_Ready)
	new key[36]
	ARP_GetUserKey(id,key,charsmax(key))
	if(equal(key,"H9:",3))
		return PLUGIN_CONTINUE

	copy(g_TagKey[id],charsmax(g_TagKey[]),key)
	if(g_TagKey[id][0] && tags_on())
		keep_rejoin()
	return PLUGIN_CONTINUE
}

// ARP_H9Central: he plays this central character now ("c<number>"). His squad as havoc9.org keeps it, and those of it who play here go
// with its leader again
public H9Tags_Ready(id,const member[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id) || is_user_bot(id) || !member[0])
		return
	copy(g_TagKey[id],charsmax(g_TagKey[]),member)
	if(sq_on(id))
		sq_ask(id,0,"")
}

// ARP_H9Central: he does not play his central character any more. The squad stays on havoc9.org
public H9Tags_Gone(id)
{
	if(id < 1 || id > MAX_PLAYERS || g_TagKey[id][0] != 'c')
		return
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Lead[p] == id)
			g_Lead[p] = 0
	g_Lead[id] = 0
	g_TagKey[id][0] = 0
	sq_clear(id)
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
	// a question nobody answered
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		new by = g_Asker[p]
		if(!by || get_gametime() <= g_AskTill[p])
			continue
		g_Asker[p] = 0
		if(is_user_connected(p) && is_user_connected(by) && get_user_userid(by) == g_AskedBy[p])
		{
			new name[33]
			get_user_name(p,name,charsmax(name))
			pop(by,false,"%s did not answer",name)
		}
	}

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
			if(sq_on(p))
				sq_ask(p,2,"")
			untag(p)
		}
	}
	grp_keys()
}

// The game's grenade never hurts the thrower's squad (reTS h9_quickthrow.cpp): each player's group here (H9Tags_GroupOf, 0 none) goes into
// his physics key h9grp, which the game reads; put only when it changed
grp_keys()
{
	new num[12]
	for(new id = 1;id <= MAX_PLAYERS;id++)
	{
		if(!is_user_connected(id))
			continue
		new grp = H9Tags_GroupOf(id)
		if(grp == g_GrpKey[id])
			continue
		g_GrpKey[id] = grp
		num_to_str(grp,num,charsmax(num))
		engfunc(EngFunc_SetPhysicsKeyValue,id,"h9grp",num)
	}
}

// ---------------------------------------------------------------------------------------------------------------------- the squad (central characters)

bool:sq_on(id)
	return tags_on() && id >= 1 && id <= MAX_PLAYERS && g_TagKey[id][0] == 'c' && is_plugin_loaded("ARP_H9Central.amxx",true) >= 0

sq_ask(id,what,const member[])
{
	if(callfunc_begin("H9Central_Squad","ARP_H9Central.amxx") != 1)
		return
	callfunc_push_int(id)
	callfunc_push_int(what)
	callfunc_push_str(member,false)
	callfunc_end()
}

sq_clear(id)
{
	g_SqLeader[id][0] = 0
	g_SqNum[id] = 0
	g_SqShow[id] = false
	g_SqOther[id][0] = 0
}

bool:sq_has(id,const member[])
{
	if(!member[0])
		return false
	for(new k;k < g_SqNum[id];k++)
		if(equal(g_SqMember[id][k],member))
			return true
	return false
}

sq_copy(from,to)
{
	copy(g_SqLeader[to],charsmax(g_SqLeader[]),g_SqLeader[from])
	g_SqNum[to] = g_SqNum[from]
	for(new k;k < g_SqNum[from];k++)
	{
		copy(g_SqMember[to][k],charsmax(g_SqMember[][]),g_SqMember[from][k])
		copy(g_SqName[to][k],charsmax(g_SqName[][]),g_SqName[from][k])
		copy(g_SqWhere[to][k],charsmax(g_SqWhere[][]),g_SqWhere[from][k])
	}
}

// the name of a member: his player's here, else his character's as havoc9.org said it
sq_name(id,const member[],out[],len)
{
	new p = key_player(member)
	if(p)
	{
		get_user_name(p,out,len)
		return
	}
	for(new k;k < g_SqNum[id];k++)
		if(equal(g_SqMember[id][k],member))
		{
			copy(out,len,g_SqName[id][k])
			return
		}
	copy(out,len,"somebody")
}

public H9Tags_SquadBegin(id,what,code,const err[],const leader[])
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return
	if(code == 200)
	{
		copy(g_SqLeader[id],charsmax(g_SqLeader[]),leader)
		g_SqNum[id] = 0
		return
	}
	g_SqShow[id] = false
	if(!what || !code)
		return
	if(equal(err,"full"))
		say(id,"That squad is full: eight with its leader.")
	else if(equal(err,"in_squad"))
		say(id,"Leave your squad first.")
	else if(equal(err,"not_here"))
		say(id,"That leader is not on this server any more.")
	else if(equal(err,"not_leader"))
		say(id,"Only the squad's leader does that.")
	else
		say(id,"The squad could not be changed now. Try again.")
}

public H9Tags_SquadMember(id,const member[],const name[],const where[])
{
	if(id < 1 || id > MAX_PLAYERS || g_SqNum[id] >= SQ_MAX)
		return
	new k = g_SqNum[id]++
	copy(g_SqMember[id][k],charsmax(g_SqMember[][]),member)
	copy(g_SqName[id][k],charsmax(g_SqName[][]),name)
	copy(g_SqWhere[id][k],charsmax(g_SqWhere[][]),where)
}

public H9Tags_SquadEnd(id,what,code)
{
	if(id < 1 || id > MAX_PLAYERS || !is_user_connected(id))
		return
	if(code != 200)
	{
		if(!code && what)
			say(id,"HAVOC 9 does not answer. Try again in a moment.")
		g_SqShow[id] = false
		return
	}
	if(!g_SqLeader[id][0])
		g_SqNum[id] = 0
	sq_apply(id,what)
	if(g_SqShow[id])
	{
		g_SqShow[id] = false
		squad_window(id)
	}
}

// The squad as it is now: whoever of it plays here goes with its leader when he is here, and sees the same squad
sq_apply(id,what)
{
	new lead = key_player(g_SqLeader[id]),name[33],other[33]
	for(new k;k < g_SqNum[id];k++)
	{
		new p = key_player(g_SqMember[id][k])
		if(!p)
			continue
		if(p != id)
			sq_copy(id,p)
		g_Lead[p] = lead && p != lead ? lead : 0
	}
	if(!g_SqNum[id])
		g_Lead[id] = 0
	// whoever here went with him and is not in his squad any more
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Lead[p] && (g_Lead[p] == id || g_Lead[p] == lead) && !sq_has(id,g_TagKey[p]))
		{
			g_Lead[p] = 0
			sq_clear(p)
		}

	get_user_name(id,name,charsmax(name))
	switch(what)
	{
		case 1:
		{
			if(lead)
			{
				get_user_name(lead,other,charsmax(other))
				pop(id,true,"You are in %s's squad now",other)
				say(id,"Untag yourself with the use key on them, or Leave squad in /menu.")
				pop(lead,true,"%s is in your squad now",name)
			}
		}
		case 2:
		{
			say(id,"You left the squad.")
			for(new k;k < g_SqNum[id];k++)
			{
				new p = key_player(g_SqMember[id][k])
				if(p && p != id)
				{
					say(p,"%s left the squad.",name)
					sq_ask(p,0,"")
				}
			}
			for(new p = 1;p <= MAX_PLAYERS;p++)
				if(g_Lead[p] == id)
					g_Lead[p] = 0
			sq_clear(id)
			g_Lead[id] = 0
		}
		case 3:
		{
			new p = key_player(g_SqOther[id])
			if(p)
			{
				g_Lead[p] = 0
				sq_clear(p)
				say(p,"%s sent you out of the squad.",name)
				get_user_name(p,other,charsmax(other))
				say(id,"%s is out of your squad.",other)
			}
			else
				say(id,"They are out of your squad.")
		}
		case 4:
		{
			sq_name(id,g_SqLeader[id],other,charsmax(other))
			for(new k;k < g_SqNum[id];k++)
			{
				new p = key_player(g_SqMember[id][k])
				if(p)
					say(p,"%s leads the squad now.",other)
			}
		}
	}
	g_SqOther[id][0] = 0
}

// ---------------------------------------------------------------------------------------------------------------------- the window

public EventMenu(const name[],const data[],len)
{
	#pragma unused name,len

	new id = data[0]
	if(id < 1 || id > MAX_PLAYERS || !tags_on() || is_user_bot(id))
		return PLUGIN_CONTINUE
	ARP_AddMenuItem(id,"Squad","CmdSquad")
	if(leads(id))
		ARP_AddMenuItem(id,"Untag all","CmdUntagAll")
	// a leader may leave too: the lead goes to the member of longest standing
	if(leads(id) || g_Lead[id] || (sq_on(id) && g_SqNum[id]))
		ARP_AddMenuItem(id,"Leave squad","CmdLeaveSquad")
	return PLUGIN_CONTINUE
}

// whether he leads a group: on havoc9.org, or here
bool:leads(id)
{
	if(sq_on(id))
		return g_SqNum[id] > 1 && equal(g_SqLeader[id],g_TagKey[id])
	return H9Tags_Count(id) > 0
}

public CmdSquad(id)
{
	if(!tags_on() || !is_user_connected(id))
		return PLUGIN_HANDLED
	if(sq_on(id))
	{
		g_SqShow[id] = true
		sq_ask(id,0,"")
	}
	else
		squad_window(id)
	return PLUGIN_HANDLED
}

public CmdUntagAll(id)
{
	if(!tags_on() || !leads(id))
		return PLUGIN_HANDLED
	if(sq_on(id))
	{
		for(new k;k < g_SqNum[id];k++)
			if(!equal(g_SqMember[id][k],g_TagKey[id]))
			{
				copy(g_SqOther[id],charsmax(g_SqOther[]),g_SqMember[id][k])
				sq_ask(id,3,g_SqMember[id][k])
			}
		return PLUGIN_HANDLED
	}
	new name[33]
	get_user_name(id,name,charsmax(name))
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Lead[p] == id)
		{
			untag(p)
			say(p,"%s untagged everybody: you no longer go with them.",name)
		}
	say(id,"Nobody goes with you now.")
	return PLUGIN_HANDLED
}

public CmdLeaveSquad(id)
{
	if(!tags_on())
		return PLUGIN_HANDLED
	if(sq_on(id))
	{
		sq_ask(id,2,"")
		return PLUGIN_HANDLED
	}
	if(g_Lead[id])
	{
		CtxLeave(id,g_Lead[id])
		return PLUGIN_HANDLED
	}
	// this server's group: the first one tagged to him leads it now
	new next
	for(new p = 1;p <= MAX_PLAYERS && !next;p++)
		if(g_Lead[p] == id)
			next = p
	if(!next)
		return PLUGIN_HANDLED
	new name[33],other[33]
	get_user_name(id,name,charsmax(name))
	get_user_name(next,other,charsmax(other))
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(g_Lead[p] == id && p != next)
			g_Lead[p] = next
	g_Lead[next] = 0
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(p == next || g_Lead[p] == next)
			say(p,"%s left the squad. %s leads it now.",name,other)
	say(id,"You left the squad. %s leads it now.",other)
	return PLUGIN_HANDLED
}

bool:ships_crew(id,p)
{
	if(is_plugin_loaded("ARP_H9Ships.amxx",true) < 0 || callfunc_begin("H9Ships_CrewHere","ARP_H9Ships.amxx") != 1)
		return false
	callfunc_push_int(id)
	callfunc_push_int(p)
	return callfunc_end() > 0
}

// the crew of the ship he stands in, who play here and could join him
crew_count(id)
{
	new n
	for(new p = 1;p <= MAX_PLAYERS;p++)
		if(p != id && is_user_connected(p) && !is_user_bot(p) && !g_Lead[p] && !H9Tags_Count(p) && ships_crew(id,p) && !hostile(id,p))
			n++
	return n
}

squad_window(id)
{
	new title[48],line[96],info[28],hp[24],lead
	new bool:central = sq_on(id)
	new menu
	if(central && g_SqNum[id])
	{
		formatex(title,charsmax(title),"Squad (%d of %d)",g_SqNum[id],SQ_MAX)
		menu = menu_create(title,"SquadMenu")
		for(new k;k < g_SqNum[id];k++)
		{
			new p = key_player(g_SqMember[id][k])
			hp[0] = 0
			if(p && is_user_alive(p))
				formatex(hp,charsmax(hp),", %d HP",get_user_health(p))
			formatex(line,charsmax(line),"%s%s  -  %s%s",g_SqName[id][k],equal(g_SqMember[id][k],g_SqLeader[id]) ? " (leader)" : "",
				!g_SqWhere[id][k][0] ? "logged off" : equal(g_SqWhere[id][k],"here") ? "here" : g_SqWhere[id][k],hp)
			menu_additem(menu,line,g_SqMember[id][k])
		}
	}
	else
	{
		lead = g_Lead[id] ? g_Lead[id] : id
		new n = 1 + H9Tags_Count(lead)
		formatex(title,charsmax(title),n > 1 ? "Squad (%d of %d)" : "Squad: nobody with you yet",n,SQ_MAX)
		menu = menu_create(title,"SquadMenu")
		for(new p = 1;p <= MAX_PLAYERS;p++)
		{
			if(p != lead && g_Lead[p] != lead)
				continue
			if(n == 1)
				break
			new name[33]
			get_user_name(p,name,charsmax(name))
			formatex(line,charsmax(line),"%s%s  -  here, %d HP",name,p == lead ? " (leader)" : "",is_user_alive(p) ? get_user_health(p) : 0)
			formatex(info,charsmax(info),"#p%d",p)
			menu_additem(menu,line,info)
		}
	}
	if(crew_count(id))
		menu_additem(menu,"Invite my crew","#crew")
	if(leads(id))
		menu_additem(menu,"Untag all","#all")
	if(leads(id) || g_Lead[id] || (central && g_SqNum[id]))
		menu_additem(menu,"Leave squad","#leave")
	if(!menu_items(menu))
		menu_additem(menu,"Use key on a player: tag","#none")
	arpvgui_menu_display(id,menu,"arptags.squad",title,"SquadMenu")
}

public SquadMenu(id,menu,item)
{
	if(item == MENU_EXIT)
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}
	new access,info[28],text[2],callback
	menu_item_getinfo(menu,item,access,info,charsmax(info),text,charsmax(text),callback)
	menu_destroy(menu)

	if(equal(info,"#crew"))
		invite_crew(id)
	else if(equal(info,"#all"))
		CmdUntagAll(id)
	else if(equal(info,"#leave"))
		CmdLeaveSquad(id)
	else if(info[0] == 'c' && leads(id) && !equal(info,g_TagKey[id]))
		member_menu(id,info)
	else if(equal(info,"#p",2) && leads(id))
	{
		new p = str_to_num(info[2])
		if(p >= 1 && p <= MAX_PLAYERS && p != id && g_Lead[p] == id && g_TagKey[p][0])
			member_menu(id,g_TagKey[p])
	}
	return PLUGIN_HANDLED
}

member_menu(id,const member[])
{
	new name[33],title[64],kick[28],lead[28]
	sq_name(id,member,name,charsmax(name))
	formatex(title,charsmax(title),"Squad: %s",name)
	formatex(kick,charsmax(kick),"k%s",member)
	formatex(lead,charsmax(lead),"l%s",member)
	new menu = menu_create(title,"MemberMenu")
	menu_additem(menu,"Send out of the squad",kick)
	menu_additem(menu,"Make leader",lead)
	arpvgui_menu_display(id,menu,"arptags.member",title,"MemberMenu")
}

public MemberMenu(id,menu,item)
{
	if(item == MENU_EXIT)
	{
		menu_destroy(menu)
		return PLUGIN_HANDLED
	}
	new access,info[28],text[2],callback
	menu_item_getinfo(menu,item,access,info,charsmax(info),text,charsmax(text),callback)
	menu_destroy(menu)
	if(!leads(id) || !info[1])
		return PLUGIN_HANDLED

	new member[26]
	copy(member,charsmax(member),info[1])
	if(sq_on(id))
	{
		copy(g_SqOther[id],charsmax(g_SqOther[]),member)
		sq_ask(id,info[0] == 'k' ? 3 : 4,member)
		return PLUGIN_HANDLED
	}
	new p = key_player(member)
	if(!p || g_Lead[p] != id)
		return PLUGIN_HANDLED
	if(info[0] == 'k')
		CtxUntag(id,p)
	else
	{
		// this server's group: everybody goes with the new leader
		new name[33]
		get_user_name(p,name,charsmax(name))
		for(new q = 1;q <= MAX_PLAYERS;q++)
			if(g_Lead[q] == id && q != p)
				g_Lead[q] = p
		g_Lead[p] = 0
		g_Lead[id] = p
		for(new q = 1;q <= MAX_PLAYERS;q++)
			if(q == p || g_Lead[q] == p)
				say(q,"%s leads the squad now.",name)
	}
	return PLUGIN_HANDLED
}

// Invite my crew: each of the crew of the ship he stands in who plays here, is in no group and is no enemy is asked, as with the use key
invite_crew(id)
{
	new n
	for(new p = 1;p <= MAX_PLAYERS;p++)
	{
		if(p == id || !is_user_connected(p) || is_user_bot(p) || g_Lead[p] || H9Tags_Count(p) || hostile(id,p) || !ships_crew(id,p))
			continue
		if(sq_on(id) && g_SqNum[p] && !sq_has(id,g_TagKey[p]))
			continue
		CtxTag(id,p)
		n++
	}
	if(!n)
		say(id,"Nobody of your crew here can be asked.")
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
		if(!lead || !g_TagKey[p][0] || !g_TagKey[lead][0] || sq_on(p))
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
