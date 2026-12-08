#include <amxmodx>
#include <fakemeta>
#include <ApolloRP>
#include <ApolloRP_H9Teams>
#include <ApolloRP_H9Siege>
#include <ApolloRP_H9Cover>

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
// Its cvars: arp_h9_marks 0 (stock Apollo RP: no marks; arp.cfg ships 1), arp_h9_marks_height 52 (units over the origin, which is the hull's centre: about 88 over the feet),
// arp_h9_marks_scale 0.25. All read live. Without the sprite the plugin says so once and makes no mark; without ARP_Siege a siege is never on, and only the Middle Sea Republic
// and the Insurrection mark each other.

#define FM_MARK_SPR "sprites/tsm_obj_mark.spr"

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
new bool:g_NoSiege                              // ARP_Siege is not loaded: no siege is ever on
new g_Max
new g_Faction[MAX_PLAYERS + 1]                  // his player-made faction, 0 for none
new bool:g_Covered[MAX_PLAYERS + 1]              // he is disguised (ApolloRP_H9Cover.inc), asked twice a second: no mark
new Float:g_CoverNext[MAX_PLAYERS + 1]
new g_Side[MAX_PLAYERS + 1]                     // his side when the relations were asked for last, once a second
new g_War[MAX_PLAYERS + 1][(MAX_PLAYERS >> 5) + 1]       // bit by bit, the players whose side is at war with his,
new g_Friend[MAX_PLAYERS + 1][(MAX_PLAYERS >> 5) + 1]    // and those whose side is a friend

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

	g_Mark[id] = ent
	if(ent < sizeof g_Owner)
		g_Owner[ent] = id

	return ent
}

public plugin_init()
{
	p_Marks = register_cvar("arp_h9_marks","0")
	p_Height = register_cvar("arp_h9_marks_height","52")
	p_Scale = register_cvar("arp_h9_marks_scale","0.25")

	// after every plugin's precache, so the marks are known to exist
	if(g_MarkOk)
	{
		register_forward(FM_PlayerPostThink,"marks_PostThink",1)
		register_forward(FM_AddToFullPack,"marks_AddToFullPack",0)
		set_task(1.0,"marks_relations",_,_,_,"b")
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
		marks_hide(id)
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
		marks_hide(id)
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
	if(a == ARP_H9_TEAM_NONE || b == ARP_H9_TEAM_NONE || a == b)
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

// every frame of a player: his mark shown over his head while he can carry one, hidden else
public marks_PostThink(id)
{
	if(id < 1 || id > g_Max)
		return FMRES_IGNORED

	new ent = g_Mark[id]
	if(ent <= 0 || !pev_valid(ent))
		return FMRES_IGNORED

	new bool:unseen = (pev(id,pev_effects) & FM_EF_NODRAW) != 0 || (pev(id,pev_rendermode) != 0 && Float:pev(id,pev_renderamt) <= 1.0)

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

// a mark goes only to a viewer its player is hostile to
public marks_AddToFullPack(es,e,ent,host,hostflags,player,pSet)
{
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
