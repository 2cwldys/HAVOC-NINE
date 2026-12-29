#include <amxmodx>
#include <amxmisc>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>
#include <ApolloRP_H9Cover>
#include <ApolloRP_H9Cloak>
#include <ApolloRP_H9Wanted>

// H9: pev() with two arguments gives a float field cut to a whole number (fakemeta pev.cpp: return (cell)rets.f), which Float: then reads
// as a tiny float (300 health became 4e-43): a float field is read by reference here
stock Float:pev_f(ent,field)
{
	new Float:v
	pev(ent,field,v)
	return v
}

// H9: ARP_FactionMarks -- a red mark over the head of a player of a hostile faction, seen only by his enemies (docs\ARP_SIEGE.txt, 9).
//
// WHO IS HOSTILE. With Apollo RP's team play running (arp_teamplay_on, set by ARP_TS) a player's faction is his team field (pev team): ARP_TS writes the team of his job there and
// tsrp_roambots the team of each roaming citizen (1 the Middle Sea Republic, 2 the Insurrection, 3 the Proletarians). The Middle Sea Republic and the Insurrection are hostile to
// each other always; while any town is in siege (ARP_H9_SiegeAny) every faction is hostile to the other two. The factions that players make (docs\ARP_FACTIONS.txt) are each a side
// of their own: hostile always to a side they are at war with, the Republic and the Insurrection too, never to a friend, not even in a siege, and to the rest only in a siege
// (ARP_H9_Relation; with arp_h9_factions_relations 0 nobody is at war or a friend). A player of no faction (team 0: joining, spectating) marks nobody and is marked by nobody.
//
// THE MARK is the siege objective's attack reticle (sprites/tsm_obj_mark.spr, frame group 0, the red target reticle ts_matchmode puts over the objective a side attacks), drawn
// additive with the depth test (kRenderTransAdd), so a wall hides it as it hides the player. One per player slot, made at precache while only the world and the player slots exist,
// so the marks take the edicts right after the players and are never cut from a crowded view (ts_matchmode's class icons do the same). Each stays hidden (EF_NODRAW: never sent)
// while its player is dead, gone or invisible, and follows his head at every one of his frames (arp_h9_marks_height over his origin). AddToFullPack sends a mark only to a
// viewer it is hostile to: his own side never sees one over him, and he never sees his own.
//
// THE STARS (arp_h9_marks_stars): the members of a faction that has a bounty on a player see over his head how wanted he is with them, 1 to 5 gold stars (sprites/h9_wanted.spr, made by
// modelling/arpicons/make_wanted_sprite.py; the stars of the WANTED panel, ARP_H9Wanted). Another faction sees its own count, or none. One entity for each player slot, as for the marks;
// AddToFullPack gives each viewer the frame of his own faction, and the height: just over the head, or above the red mark when he sees that one, above the handcuff symbol, and above the
// typing bubble.
//
// A WANTED PLAYER OF ONE'S OWN FACTION is marked too (arp_h9_marks_wanted): somebody whose faction wants him on sight (four stars or more with it, the bounty at which its
// bots shoot him: arp_h9_wanted_attack) shows its members the red mark whatever his side is, a teammate included, as an enemy would. The stars decide, so a disguise, a pair of cuffs
// or a faction with no bounty on him show nothing. It needs arp_h9_marks_stars 1: the stars are what is looked at.
//
// THE TAG ARROW (arp_h9_tags, ARP_H9Tags): a small purple arrow over the head of every player tagged to a leader, seen by the others of his group (his
// leader, and the others tagged to that leader), never by himself; and a purple crown over the leader, seen by those tagged to him (frame 1 of the
// same sprite, so the client's chat bubble rises over both). For a squad kept on havoc9.org its members see each other's arrows whether or not its
// leader plays here (H9Tags_GroupOf). It takes the lowest place free over the head (over the handcuff symbol, the red mark
// and the typing bubble), and the stars go above it for a viewer who sees both. sprites/h9_tag.spr, modelling\arpicons\make_tag_sprite.py.
//
// Its cvars: arp_h9_marks 0 (stock Apollo RP: no marks; arp.cfg ships 1), arp_h9_marks_height 52 (units over the origin, which is the hull's centre: about 88 over the feet),
// arp_h9_marks_scale 0.25. All read live. Without the sprite the plugin says so once and makes no mark; without ARP_Siege a siege is never on, and only the Middle Sea Republic
// and the Insurrection mark each other.

#define FM_MARK_SPR "sprites/tsm_obj_mark.spr"

#define FM_STARS_SPR "sprites/h9_wanted.spr"
#define FM_STARS_SCALE 0.22                     // 28 by 6 units
#define FM_STARS_HEAD 47.0                      // the stars' middle over his origin: with nothing else there
#define FM_STARS_CUFFS 74.0                     // over the handcuff symbol, whose top is at 68
#define FM_STARS_GAP 6.0                        // over the top of the red mark and of the typing bubble
#define FM_MARK_HALF 32.0                       // half the height of the red mark's picture, at a scale of 1

#define FM_TYPING_HALF 48.0                     // and half the typing bubble's

#define FM_TAG_SPR "sprites/h9_tag.spr"
#define FM_TAG_SCALE 0.25                       // 8 by 8 units
#define FM_TAG_STEP 9.0                         // from the arrow's middle to the middle of the stars over it

#define FM_WANTED_STARS 4                       // the stars at which a faction's bots shoot a player on sight (h9_stars)

#define FM_EF_NODRAW 128
#define FM_MOVETYPE_NOCLIP 8
#define FM_SOLID_NOT 0
#define FM_RENDER_TRANSADD 5
#define FM_RENDERFX_NONE 0

new p_Marks
new p_Height
new p_Scale
new p_TeamsOn

new g_Mark[MAX_PLAYERS + 1]                     // the mark entity of each player slot, 0 when none was made
new g_Owner[2048]                               // edict -> the player slot whose mark it is, 0 for any other entity
new bool:g_MarkOk                               // the sprite is installed and precached
new p_Stars
new p_Wanted
new g_StarEnt[MAX_PLAYERS + 1]                  // the stars of each player slot
new g_StarOwner[2048]                           // edict -> the player slot whose stars they are
new bool:g_StarOk
new g_Stars[MAX_PLAYERS + 1][MAX_PLAYERS + 1]   // player, viewer: the stars he sees over him, asked once a second
new bool:g_StarAny[MAX_PLAYERS + 1]             // somebody sees some
new bool:g_Cuffed[MAX_PLAYERS + 1]
new g_Typing[MAX_PLAYERS + 1]                   // his typing bubble (ts_floatchat), 0 for none
new bool:g_NoSiege                              // ARP_Siege is not loaded: no siege is ever on
new g_Max
new g_Faction[MAX_PLAYERS + 1]                  // his player-made faction, 0 for none
new bool:g_Covered[MAX_PLAYERS + 1]              // he is disguised (ApolloRP_H9Cover.inc), asked twice a second: no mark
new Float:g_CoverNext[MAX_PLAYERS + 1]
new g_Side[MAX_PLAYERS + 1]                     // his side when the relations were asked for last, once a second
new g_War[MAX_PLAYERS + 1][(MAX_PLAYERS >> 5) + 1]       // bit by bit, the players whose side is at war with his,
new g_Friend[MAX_PLAYERS + 1][(MAX_PLAYERS >> 5) + 1]    // and those whose side is a friend

// THE SOLDIERS' MARKS (arp_h9_marks_npcs): msscript's faction soldiers (ARP_H9Guards; the body's noise1 is ms_guard, its team field its side) carry the same red mark,
// from FM_NPC_MARKS kept for them at precache. A soldier's mark goes only to a viewer that its side shoots at: one named for that side in arp_h9_guard_foes.
#define FM_NPC_MARKS 32
#define FM_NPC_SIDES 24
new p_Npcs
new p_GuardFoes
new g_NpcMark[FM_NPC_MARKS]                     // the marks kept for the soldiers
new g_NpcBody[FM_NPC_MARKS]                     // the soldier each is over, 0: none
new g_NpcSlot[2048]                             // edict -> 1 + the index of the soldiers' mark it is, 0 for any other entity

new g_TagEnt[MAX_PLAYERS + 1]                   // the tag arrow of each player slot
new g_TagOwner[2048]                            // edict -> the player slot whose arrow it is
new bool:g_TagOk
new g_TagLead[MAX_PLAYERS + 1]                  // the leader he is tagged to (ARP_H9Tags), asked once a second
new bool:g_TagLeads[MAX_PLAYERS + 1]            // he is a leader somebody here is tagged to: the crown
new g_TagGroup[MAX_PLAYERS + 1]                 // the group he is in here (ARP_H9Tags' H9Tags_GroupOf), 0 none: its members see each other
new g_FoeSide[FM_NPC_SIDES],g_FoeSides
new g_FoeBits[FM_NPC_SIDES][(MAX_PLAYERS >> 5) + 1]

public plugin_natives()
	set_native_filter("marks_NativeFilter")

// Loads without ARP_Siege: its natives that are not there answer 0 (no siege)
public marks_NativeFilter(const name[],index,trap)
{
	#pragma unused index

	if(equal(name,"ARP_H9_Siege",12))
	{
		g_NoSiege = true

		return PLUGIN_HANDLED
	}

	return trap ? PLUGIN_CONTINUE : PLUGIN_HANDLED
}

public plugin_precache()
{
	marks_precache()
	stars_precache()
	tags_precache()
}

// The arrow is needed by a client only when arp.cfg has the tags on
tags_precache()
{
	if(!h9_cfg_num("arp_h9_tags",0) || !file_exists(FM_TAG_SPR))
		return

	precache_model(FM_TAG_SPR)
	g_TagOk = true
	g_Max = min(get_maxplayers(),MAX_PLAYERS)

	for(new id = 1;id <= g_Max;id++)
	{
		new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
		if(!ent)
			break

		engfunc(EngFunc_SetModel,ent,FM_TAG_SPR)
		set_pev(ent,pev_classname,"arp_tag_arrow")
		set_pev(ent,pev_owner,id)
		set_pev(ent,pev_movetype,FM_MOVETYPE_NOCLIP)
		set_pev(ent,pev_solid,FM_SOLID_NOT)
		set_pev(ent,pev_rendermode,kRenderNormal)
		set_pev(ent,pev_renderfx,kRenderFxNoDissipation)
		set_pev(ent,pev_renderamt,0.0)
		set_pev(ent,pev_scale,FM_TAG_SCALE)
		set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)

		g_TagEnt[id] = ent
		if(ent < sizeof g_TagOwner)
			g_TagOwner[ent] = id
	}
}

// The sprite is needed by a client only when arp.cfg has the stars on
stars_precache()
{
	if(!h9_cfg_num("arp_h9_marks_stars",0) || !file_exists(FM_STARS_SPR))
		return

	precache_model(FM_STARS_SPR)
	g_StarOk = true
	g_Max = min(get_maxplayers(),MAX_PLAYERS)

	for(new id = 1;id <= g_Max;id++)
	{
		new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
		if(!ent)
			break

		engfunc(EngFunc_SetModel,ent,FM_STARS_SPR)
		set_pev(ent,pev_classname,"arp_wanted_stars")
		set_pev(ent,pev_owner,id)
		set_pev(ent,pev_movetype,FM_MOVETYPE_NOCLIP)
		set_pev(ent,pev_solid,FM_SOLID_NOT)
		// solid and unlit, so that they read in the dark: ARP_JailMod's handcuff symbol says why a renderamt of 0 under this renderfx does it
		set_pev(ent,pev_rendermode,kRenderNormal)
		set_pev(ent,pev_renderfx,kRenderFxNoDissipation)
		set_pev(ent,pev_renderamt,0.0)
		set_pev(ent,pev_scale,FM_STARS_SCALE)
		set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)

		g_StarEnt[id] = ent
		if(ent < sizeof g_StarOwner)
			g_StarOwner[ent] = id
	}
}

marks_precache()
{
	if(!file_exists(FM_MARK_SPR))
	{
		log_amx("[ARP] %s is not installed: no faction marks on this map.",FM_MARK_SPR)

		return
	}

	precache_model(FM_MARK_SPR)
	g_MarkOk = true

	g_Max = min(get_maxplayers(),MAX_PLAYERS)

	for(new id = 1;id <= g_Max;id++)
	{
		if(!marks_make(id))
		{
			log_amx("[ARP] faction marks: no mark could be made for slot %d.",id)

			break
		}
	}

	if(!h9_cfg_num("arp_h9_marks_npcs",0))
		return

	for(new k;k < FM_NPC_MARKS;k++)
	{
		new ent = marks_make(0)
		if(!ent)
			break
		g_NpcMark[k] = ent
		if(ent < sizeof g_NpcSlot)
			g_NpcSlot[ent] = k + 1
	}
}

marks_make(id)
{
	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!ent)
		return 0

	engfunc(EngFunc_SetModel,ent,FM_MARK_SPR)
	set_pev(ent,pev_classname,"arp_faction_mark")
	set_pev(ent,pev_owner,id)
	set_pev(ent,pev_movetype,FM_MOVETYPE_NOCLIP)
	set_pev(ent,pev_solid,FM_SOLID_NOT)
	set_pev(ent,pev_rendermode,FM_RENDER_TRANSADD)
	set_pev(ent,pev_renderfx,FM_RENDERFX_NONE)
	set_pev(ent,pev_renderamt,255.0)
	set_pev(ent,pev_scale,0.25)
	// the frame group: 0 the red reticle
	set_pev(ent,pev_frame,0.0)
	set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)

	if(id)
	{
		g_Mark[id] = ent
		if(ent < sizeof g_Owner)
			g_Owner[ent] = id
	}

	return ent
}

public plugin_init()
{
	p_Marks = register_cvar("arp_h9_marks","0")
	p_Height = register_cvar("arp_h9_marks_height","52")
	p_Scale = register_cvar("arp_h9_marks_scale","0.25")

	p_Stars = register_cvar("arp_h9_marks_stars","0")
	p_Wanted = register_cvar("arp_h9_marks_wanted","0")
	// 1: msscript's faction soldiers carry the red mark too (THE SOLDIERS' MARKS); read at the map's start
	p_Npcs = register_cvar("arp_h9_marks_npcs","0")

	// after every plugin's precache, so the marks are known to exist
	if(g_MarkOk)
	{
		register_forward(FM_PlayerPostThink,"marks_PostThink",1)
		register_forward(FM_AddToFullPack,"marks_AddToFullPack",0)
		set_task(1.0,"marks_relations",_,_,_,"b")
		if(g_NpcMark[0])
		{
			register_forward(FM_StartFrame,"npc_marks_frame",1)
			set_task(0.5,"npc_marks_find",_,_,_,"b")
		}
	}
	if(g_TagOk)
	{
		register_forward(FM_PlayerPostThink,"tags_PostThink",1)
		register_forward(FM_AddToFullPack,"tags_AddToFullPack",0)
		register_forward(FM_AddToFullPack,"tags_AddToFullPackPost",1)
		set_task(1.0,"tags_ask",_,_,_,"b")
	}
	if(g_StarOk)
	{
		register_forward(FM_PlayerPostThink,"stars_PostThink",1)
		register_forward(FM_AddToFullPack,"stars_AddToFullPack",0)
		register_forward(FM_AddToFullPack,"stars_AddToFullPackPost",1)
		set_task(1.0,"stars_ask",_,_,_,"b")
	}
}

// The core runs this from its plugin_precache, before this plugin's own plugin_precache and plugin_init.
public ARP_Init()
	ARP_RegisterPlugin("FactionMarks",ARP_VERSION,"H9","A red mark over the players of a hostile faction, seen only by their enemies")

public ARP_Error(const Reason[])
{
	#pragma unused Reason

	marks_hide_all()
	pause("d")
}

public client_disconnected(id)
{
	if(id >= 1 && id <= MAX_PLAYERS)
	{
		marks_hide(id)
		stars_hide(id)
		tags_hide(id)
		g_StarAny[id] = false
		g_TagLead[id] = 0
	}
}

marks_hide(id)
{
	new ent = g_Mark[id]

	if(ent > 0 && pev_valid(ent))
		set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)
}

marks_hide_all()
{
	for(new id = 1;id <= g_Max;id++)
	{
		marks_hide(id)
		stars_hide(id)
	}
}

stars_hide(id)
{
	new ent = g_StarEnt[id]

	if(ent > 0 && pev_valid(ent) && !(pev(ent,pev_effects) & FM_EF_NODRAW))
		set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)
}

bool:stars_cuffed(id)
{
	new name[4],status[16]
	new plugin = is_plugin_loaded("ARP_JailMod.amxx",true)
	if(plugin < 0)
		return false
	get_plugin(plugin,name,3,name,3,name,3,name,3,status,15)
	if((!equal(status,"running") && !equal(status,"debug")) || callfunc_begin("H9_Cuffed","ARP_JailMod.amxx") != 1)
		return false

	callfunc_push_int(id)

	return callfunc_end() > 0
}

// Once a second: how wanted each player is with the side of each viewer. A side is asked about once for each player
public stars_ask()
{
	new side[MAX_PLAYERS + 1],first[MAX_PLAYERS + 1],bool:on = get_pcvar_num(p_Stars) > 0

	for(new v = 1;v <= g_Max;v++)
	{
		side[v] = on && is_user_connected(v) && !is_user_bot(v) ? ARP_H9_SideOf(v) : 0
		for(first[v] = 1;side[first[v]] != side[v];first[v]++) {}
	}

	for(new id = 1;id <= g_Max;id++)
	{
		g_StarAny[id] = false
		if(!on || !is_user_alive(id) || is_user_bot(id))
			continue

		for(new v = 1;v <= g_Max;v++)
		{
			g_Stars[id][v] = !side[v] ? 0 : first[v] < v ? g_Stars[id][first[v]] : h9_wanted_stars(id,side[v])
			if(g_Stars[id][v] && v != id)
				g_StarAny[id] = true
		}
		if(g_StarAny[id])
			head_things(id)
	}
}

// what else is over his head: the handcuff symbol, the typing bubble
head_things(id)
{
	g_Cuffed[id] = stars_cuffed(id)
	g_Typing[id] = 0
	for(new e = -1;(e = engfunc(EngFunc_FindEntityByString,e,"classname","ts_floatchat_bubble")) > 0;)
		if(pev(e,pev_owner) == id)
		{
			g_Typing[id] = e

			break
		}
}

// the middle of the lowest free place over his head, for that viewer: over the handcuff symbol, the red mark he sees and the typing bubble
Float:head_stack(id,host)
{
	new Float:up = FM_STARS_HEAD,Float:org[3]

	if(g_Cuffed[id])
		up = floatmax(up,FM_STARS_CUFFS)

	new mark = g_Mark[id]
	if(mark > 0 && pev_valid(mark) && !(pev(mark,pev_effects) & FM_EF_NODRAW) && marks_hostile(id,host,marks_faction(id),marks_faction(host)))
		up = floatmax(up,get_pcvar_float(p_Height) + FM_MARK_HALF * floatclamp(get_pcvar_float(p_Scale),0.05,2.0) + FM_STARS_GAP)

	pev(id,pev_origin,org)

	new typing = g_Typing[id],Float:at[3],Float:size
	if(typing > 0 && pev_valid(typing) && pev(typing,pev_owner) == id && !(pev(typing,pev_effects) & FM_EF_NODRAW))
	{
		pev(typing,pev_origin,at)
		pev(typing,pev_scale,size)
		up = floatmax(up,floatclamp(at[2] - org[2] + FM_TYPING_HALF * (size > 0.0 ? size : 1.0) + FM_STARS_GAP,0.0,128.0))
	}

	return up
}

// Every frame of a player: his stars go with him while somebody sees some
public stars_PostThink(id)
{
	if(id < 1 || id > g_Max)
		return FMRES_IGNORED

	new ent = g_StarEnt[id]
	if(ent <= 0 || !pev_valid(ent))
		return FMRES_IGNORED

	if(!g_StarAny[id] || !is_user_alive(id) || (pev(id,pev_effects) & FM_EF_NODRAW) || (pev(id,pev_rendermode) != 0 && pev_f(id,pev_renderamt) <= 1.0) || h9_cloaked(id))
	{
		stars_hide(id)

		return FMRES_IGNORED
	}

	new Float:org[3]
	pev(id,pev_origin,org)
	org[2] += FM_STARS_HEAD
	engfunc(EngFunc_SetOrigin,ent,org)
	if(pev(ent,pev_effects) & FM_EF_NODRAW)
		set_pev(ent,pev_effects,pev(ent,pev_effects) & ~FM_EF_NODRAW)

	return FMRES_IGNORED
}

// They go only to a viewer whose faction wants him
public stars_AddToFullPack(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent <= 0 || ent >= sizeof g_StarOwner || !g_StarOwner[ent])
		return FMRES_IGNORED

	new id = g_StarOwner[ent]
	if(host < 1 || host > g_Max || host == id || !g_Stars[id][host])
	{
		forward_return(FMV_CELL,0)

		return FMRES_SUPERCEDE
	}

	return FMRES_IGNORED
}

// with as many as his faction gives, above what else he sees over that head
public stars_AddToFullPackPost(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent <= 0 || ent >= sizeof g_StarOwner || !g_StarOwner[ent] || !get_orig_retval())
		return FMRES_IGNORED

	new id = g_StarOwner[ent],Float:org[3]
	if(host < 1 || host > g_Max || host == id)
		return FMRES_IGNORED

	new Float:up = head_stack(id,host)
	if(tag_seen(id,host))
		up += FM_TAG_STEP

	pev(id,pev_origin,org)
	org[2] += up
	set_es(es,ES_Origin,org)
	set_es(es,ES_Frame,float(g_Stars[id][host] - 1))

	return FMRES_IGNORED
}

// ---- the tag arrow

tags_hide(id)
{
	new ent = g_TagEnt[id]
	if(ent > 0 && pev_valid(ent) && !(pev(ent,pev_effects) & FM_EF_NODRAW))
		set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)
}

// Once a second: who is tagged to whom
public tags_ask()
{
	new bool:on = is_plugin_loaded("ARP_H9Tags.amxx",true) >= 0
	for(new id = 1;id <= g_Max;id++)
	{
		g_TagLead[id] = 0
		if(!on || !is_user_alive(id) || is_user_bot(id) || callfunc_begin("H9Tags_LeaderOf","ARP_H9Tags.amxx") != 1)
			continue
		callfunc_push_int(id)
		g_TagLead[id] = callfunc_end()
		g_TagGroup[id] = 0
		if(callfunc_begin("H9Tags_GroupOf","ARP_H9Tags.amxx") == 1)
		{
			callfunc_push_int(id)
			g_TagGroup[id] = callfunc_end()
		}
		if(g_TagGroup[id] && !g_StarAny[id])
			head_things(id)
	}
	// the leaders: the crown over them for those tagged to them
	for(new id = 1;id <= g_Max;id++)
	{
		g_TagLeads[id] = false
		if(!on || !is_user_alive(id))
			g_TagGroup[id] = 0
	}
	for(new p = 1;p <= g_Max;p++)
	{
		new lead = g_TagLead[p]
		if(lead >= 1 && lead <= g_Max && !g_TagLeads[lead] && is_user_alive(lead) && !g_TagLead[lead])
		{
			g_TagLeads[lead] = true
			if(!g_StarAny[lead])
				head_things(lead)
		}
	}
}

// whether that viewer is of his group: his leader, or tagged to the same one; for a leader's crown, one tagged to him
bool:tag_seen(id,host)
{
	if(!g_TagOk || host == id)
		return false
	new ent = g_TagEnt[id]
	if(ent <= 0 || !pev_valid(ent) || (pev(ent,pev_effects) & FM_EF_NODRAW))
		return false
	// the same group here: the leader's crown and the members' arrows, whether or not the leader plays here
	return g_TagGroup[id] && g_TagGroup[host] == g_TagGroup[id]
}

public tags_PostThink(id)
{
	if(id < 1 || id > g_Max)
		return FMRES_IGNORED

	new ent = g_TagEnt[id]
	if(ent <= 0 || !pev_valid(ent))
		return FMRES_IGNORED

	if(!g_TagGroup[id] || !is_user_alive(id) || (pev(id,pev_effects) & FM_EF_NODRAW) || (pev(id,pev_rendermode) != 0 && pev_f(id,pev_renderamt) <= 1.0) || h9_cloaked(id))
	{
		tags_hide(id)

		return FMRES_IGNORED
	}

	new Float:org[3]
	pev(id,pev_origin,org)
	org[2] += FM_STARS_HEAD
	engfunc(EngFunc_SetOrigin,ent,org)
	if(pev(ent,pev_effects) & FM_EF_NODRAW)
		set_pev(ent,pev_effects,pev(ent,pev_effects) & ~FM_EF_NODRAW)

	return FMRES_IGNORED
}

public tags_AddToFullPack(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent <= 0 || ent >= sizeof g_TagOwner || !g_TagOwner[ent])
		return FMRES_IGNORED

	new id = g_TagOwner[ent]
	if(host < 1 || host > g_Max || !tag_seen(id,host))
	{
		forward_return(FMV_CELL,0)

		return FMRES_SUPERCEDE
	}

	return FMRES_IGNORED
}

public tags_AddToFullPackPost(es,e,ent,host,hostflags,player,pSet)
{
	if(player || ent <= 0 || ent >= sizeof g_TagOwner || !g_TagOwner[ent] || !get_orig_retval())
		return FMRES_IGNORED

	new id = g_TagOwner[ent],Float:org[3]
	if(host < 1 || host > g_Max || host == id)
		return FMRES_IGNORED

	pev(id,pev_origin,org)
	org[2] += head_stack(id,host)
	set_es(es,ES_Origin,org)
	// frame 0 the arrow, frame 1 the leader's crown
	set_es(es,ES_Frame,g_TagLeads[id] ? 1.0 : 0.0)

	return FMRES_IGNORED
}

// the side of a player: his team field while team play runs, a player-made faction's own on the team those share, 0 for none
marks_faction(id)
{
	new team = pev(id,pev_team)

	if(team == ARP_H9_TEAM_FACTIONS)
		return g_Faction[id] ? ARP_H9_SIDE_BASE + g_Faction[id] : ARP_H9_TEAM_NONE

	return (team >= ARP_H9_TEAM_FIRST && team <= ARP_H9_TEAMS) ? team : ARP_H9_TEAM_NONE
}

bool:marks_on()
{
	if(!get_pcvar_num(p_Marks))
		return false

	if(!p_TeamsOn)
		p_TeamsOn = get_cvar_pointer("arp_teamplay_on")

	return p_TeamsOn && get_pcvar_num(p_TeamsOn) > 0
}

// Once a second: who is at war with whom, and who is a friend. Each two sides are asked about once
public marks_relations()
{
	new side[MAX_PLAYERS + 1],first[MAX_PLAYERS + 1],rel,bool:made

	for(new id = 1;id <= g_Max;id++)
	{
		arrayset(g_War[id],0,sizeof(g_War[]))
		arrayset(g_Friend[id],0,sizeof(g_Friend[]))
		side[id] = marks_on() && is_user_connected(id) ? marks_faction(id) : ARP_H9_TEAM_NONE
		g_Side[id] = side[id]
		if(side[id] > ARP_H9_SIDE_BASE)
			made = true
		for(first[id] = 1;side[first[id]] != side[id];first[id]++) {}
	}

	for(new a = 1;a <= g_Max && made;a++)
		for(new b = a + 1;b <= g_Max;b++)
		{
			if(side[a] == side[b] || side[a] == ARP_H9_TEAM_NONE || side[b] == ARP_H9_TEAM_NONE)
				continue

			// only a side that players made has relations that are not known without asking
			if(side[a] <= ARP_H9_SIDE_BASE && side[b] <= ARP_H9_SIDE_BASE)
				continue

			new x = first[a],y = first[b]
			if(x == a && y == b)
				rel = ARP_H9_Relation(side[a],side[b])
			else
				rel = g_War[x][y >> 5] & (1 << (y & 31)) ? H9_REL_WAR : g_Friend[x][y >> 5] & (1 << (y & 31)) ? H9_REL_FRIENDS : H9_REL_NEUTRAL

			if(rel == H9_REL_WAR)
			{
				g_War[a][b >> 5] |= 1 << (b & 31)
				g_War[b][a >> 5] |= 1 << (a & 31)
			}
			else if(rel == H9_REL_FRIENDS)
			{
				g_Friend[a][b >> 5] |= 1 << (b & 31)
				g_Friend[b][a >> 5] |= 1 << (a & 31)
			}
		}
}

// whether the sides a and b of the players one and two are hostile: the Republic and the Insurrection always, two at war always, two friends never, any other two while a town is in siege
bool:marks_hostile(one,two,a,b)
{
	if(a == ARP_H9_TEAM_NONE || b == ARP_H9_TEAM_NONE)
		return false

	// his own faction wants him on sight: he is its enemy, whatever team he is on
	if(one != two && g_Stars[one][two] >= FM_WANTED_STARS && get_pcvar_num(p_Wanted) > 0)
		return true

	if(a == b)
		return false

	if((a == ARP_H9_TEAM_MSR && b == ARP_H9_TEAM_INSURRECTION) || (a == ARP_H9_TEAM_INSURRECTION && b == ARP_H9_TEAM_MSR))
		return true

	// what was found for the sides they have now
	if(g_Side[one] == a && g_Side[two] == b)
	{
		if(g_War[one][two >> 5] & (1 << (two & 31)))
			return true
		if(g_Friend[one][two >> 5] & (1 << (two & 31)))
			return false
	}

	return !g_NoSiege && ARP_H9_SiegeAny() > 0
}

// ARP_H9Radar (callfunc): whether the players one and two of the sides a and b are hostile, by the same rule as the marks
public H9Marks_Hostile(one,two,a,b)
	return one >= 1 && one <= MAX_PLAYERS && two >= 1 && two <= MAX_PLAYERS && marks_hostile(one,two,a,b) ? 1 : 0

// every frame of a player: his mark shown over his head while he can carry one, hidden else
public marks_PostThink(id)
{
	if(id < 1 || id > g_Max)
		return FMRES_IGNORED

	new ent = g_Mark[id]
	if(ent <= 0 || !pev_valid(ent))
		return FMRES_IGNORED

	new bool:unseen = (pev(id,pev_effects) & FM_EF_NODRAW) != 0 || (pev(id,pev_rendermode) != 0 && pev_f(id,pev_renderamt) <= 1.0) || h9_cloaked(id)

	new Float:now = get_gametime()
	if(now >= g_CoverNext[id] || g_CoverNext[id] > now + 1.0)
	{
		new name[33]
		g_CoverNext[id] = now + 0.5
		g_Covered[id] = h9_cover(id,name,32) > 0
		g_Faction[id] = ARP_H9_FactionOf(id)
	}

	if(!marks_on() || !is_user_alive(id) || unseen || g_Covered[id] || marks_faction(id) == ARP_H9_TEAM_NONE)
	{
		if(!(pev(ent,pev_effects) & FM_EF_NODRAW))
			set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)

		return FMRES_IGNORED
	}

	new Float:org[3]
	pev(id,pev_origin,org)
	org[2] += get_pcvar_float(p_Height)
	engfunc(EngFunc_SetOrigin,ent,org)
	set_pev(ent,pev_scale,floatclamp(get_pcvar_float(p_Scale),0.05,2.0))

	if(pev(ent,pev_effects) & FM_EF_NODRAW)
		set_pev(ent,pev_effects,pev(ent,pev_effects) & ~FM_EF_NODRAW)

	return FMRES_IGNORED
}

// ---- the soldiers' marks

npc_mark_hide(k)
{
	new ent = g_NpcMark[k]
	if(ent > 0 && pev_valid(ent) && !(pev(ent,pev_effects) & FM_EF_NODRAW))
		set_pev(ent,pev_effects,pev(ent,pev_effects) | FM_EF_NODRAW)
}

bool:npc_body_fits(body)
{
	if(body <= 0 || !pev_valid(body) || pev(body,pev_deadflag) != 0 || pev_f(body,pev_health) <= 0.0)
		return false

	new mark[12]
	pev(body,pev_noise1,mark,11)

	return equal(mark,"ms_guard") != 0
}

// arp_h9_guard_foes, "side:id,id;side:...", as one bit for each player a side shoots at
npc_foes_read()
{
	g_FoeSides = 0
	if(!p_GuardFoes)
		p_GuardFoes = get_cvar_pointer("arp_h9_guard_foes")
	if(!p_GuardFoes)
		return

	static text[1536],rest[1536],part[256],ids[256],idrest[256]
	new word[12]
	get_pcvar_string(p_GuardFoes,text,charsmax(text))
	while(text[0] && g_FoeSides < FM_NPC_SIDES)
	{
		strtok(text,part,charsmax(part),rest,charsmax(rest),';',1)
		copy(text,charsmax(text),rest)
		new colon = contain(part,":")
		if(colon < 1)
			continue
		copy(word,min(colon,11),part)
		new s = g_FoeSides++
		g_FoeSide[s] = str_to_num(word)
		arrayset(g_FoeBits[s],0,sizeof(g_FoeBits[]))
		copy(ids,charsmax(ids),part[colon + 1])
		while(ids[0])
		{
			strtok(ids,word,11,idrest,charsmax(idrest),',',1)
			copy(ids,charsmax(ids),idrest)
			new id = str_to_num(word)
			if(id >= 1 && id <= MAX_PLAYERS)
				g_FoeBits[s][id >> 5] |= 1 << (id & 31)
		}
	}
}

bool:npc_shoots(side,viewer)
{
	for(new s;s < g_FoeSides;s++)
		if(g_FoeSide[s] == side)
			return (g_FoeBits[s][viewer >> 5] & (1 << (viewer & 31))) != 0

	return false
}

// twice a second: the marks given to the soldiers that are about, and taken from those that are gone
public npc_marks_find()
{
	if(!marks_on() || !get_pcvar_num(p_Npcs))
	{
		for(new k;k < FM_NPC_MARKS;k++)
		{
			g_NpcBody[k] = 0
			npc_mark_hide(k)
		}
		g_FoeSides = 0
		return
	}

	npc_foes_read()
	for(new k;k < FM_NPC_MARKS;k++)
		if(g_NpcBody[k] && !npc_body_fits(g_NpcBody[k]))
		{
			g_NpcBody[k] = 0
			npc_mark_hide(k)
		}

	new body = -1
	while((body = engfunc(EngFunc_FindEntityByString,body,"noise1","ms_guard")) > 0)
	{
		if(!npc_body_fits(body))
			continue
		new bool:has,free = -1
		for(new k;k < FM_NPC_MARKS && !has;k++)
		{
			if(g_NpcBody[k] == body)
				has = true
			else if(!g_NpcBody[k] && g_NpcMark[k] && free < 0)
				free = k
		}
		if(!has && free >= 0)
			g_NpcBody[free] = body
	}
}

// every frame: each soldier's mark over his head, hidden while he is not to be seen
public npc_marks_frame()
{
	new Float:org[3],Float:height = get_pcvar_float(p_Height),Float:scale = floatclamp(get_pcvar_float(p_Scale),0.05,2.0)
	for(new k,ent,body;k < FM_NPC_MARKS;k++)
	{
		body = g_NpcBody[k]
		ent = g_NpcMark[k]
		if(!body || ent <= 0)
			continue
		if(!pev_valid(body) || (pev(body,pev_effects) & FM_EF_NODRAW))
		{
			npc_mark_hide(k)
			continue
		}
		pev(body,pev_origin,org)
		org[2] += height
		engfunc(EngFunc_SetOrigin,ent,org)
		set_pev(ent,pev_scale,scale)
		if(pev(ent,pev_effects) & FM_EF_NODRAW)
			set_pev(ent,pev_effects,pev(ent,pev_effects) & ~FM_EF_NODRAW)
	}
}

// a mark goes only to a viewer its player is hostile to; a soldier's only to one its side shoots at
public marks_AddToFullPack(es,e,ent,host,hostflags,player,pSet)
{
	if(!player && ent > 0 && ent < sizeof g_NpcSlot && g_NpcSlot[ent])
	{
		new body = g_NpcBody[g_NpcSlot[ent] - 1]
		if(!body || host < 1 || host > g_Max || !pev_valid(body) || !npc_shoots(pev(body,pev_team),host))
		{
			forward_return(FMV_CELL,0)

			return FMRES_SUPERCEDE
		}

		return FMRES_IGNORED
	}

	if(player || ent <= 0 || ent >= sizeof g_Owner || !g_Owner[ent])
		return FMRES_IGNORED

	new owner = g_Owner[ent]

	if(host < 1 || host > g_Max || host == owner || !is_user_connected(owner) || !marks_hostile(owner,host,marks_faction(owner),marks_faction(host)))
	{
		forward_return(FMV_CELL,0)

		return FMRES_SUPERCEDE
	}

	return FMRES_IGNORED
}
