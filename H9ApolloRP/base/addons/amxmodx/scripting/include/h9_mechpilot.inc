// h9_mechpilot.inc: a mech's pilot, thrown dead out of its wreck as it explodes.
//
// The body is an entity of its own (classname h9_mechpilot) in the player model of the mech's faction, put into one of TS's death
// sequences and thrown up and out of the explosion. Every game's ragdolls (reTS cl_dll/h9_ragdoll.cpp) take any model drawn in a
// death sequence on a skeleton of human shape, so it falls, slumps and lies as a body does; a game without them (cl_h9_ragdoll 0,
// h9_ragdoll 0) sees the death animation. It is solid to nothing, has nothing on it, and goes after the seconds it is given.
//
// ts_matchmode (a Mech's death in a match: Mech Warrior and every mode with the Mech class) and ARP_H9Mech (a piloted mech destroyed
// in Apollo RP and the adventure, in the model the pilot wore as he climbed in) use it. A plugin calls h9pilot_precache() for each model in plugin_precache, h9pilot_body() at the
// explosion.
#if defined _h9_mechpilot_included
	#endinput
#endif
#define _h9_mechpilot_included

#include <fakemeta>

// each faction's own soldier: the first model of the Assault class (ts_matchmode.cfg's tsm_class1), and for a mech of no faction
// (ARP's gunmetal mech) a Proletarian
#define H9PILOT_MSR   "repuheavy_pack"
#define H9PILOT_INS   "XCCPSoldier-wartorn"
#define H9PILOT_FREE  "proletarian"

#define H9PILOT_CLASS "h9_mechpilot"

// models/player/<name>/<name>.mdl, precached when it is on disk; true if it is
stock bool:h9pilot_precache(const name[])
{
	new path[96]
	formatex(path,charsmax(path),"models/player/%s/%s.mdl",name,name)
	if(!file_exists(path,true))
		return false
	precache_model(path)
	return true
}

// the pilot's body where the mech went up (at: the mech's origin, a player's: the middle of his hull), facing as it faced, for life
// seconds. The model should have been precached (h9pilot_precache): H9's engine loads one that was not (a late precache), Valve's
// engine stops the server, so a plugin that may run there passes only a precached one. The entity, or 0.
stock h9pilot_body(const name[],const Float:at[3],Float:yaw,Float:life)
{
	new path[96]
	formatex(path,charsmax(path),"models/player/%s/%s.mdl",name,name)
	if(!name[0] || !file_exists(path,true))
		return 0

	new ent = engfunc(EngFunc_CreateNamedEntity,engfunc(EngFunc_AllocString,"info_target"))
	if(!pev_valid(ent))
		return 0

	set_pev(ent,pev_classname,H9PILOT_CLASS)
	engfunc(EngFunc_SetModel,ent,path)
	// a standing player's hull: it lands with its origin where a player's would be, as the model is drawn from
	engfunc(EngFunc_SetSize,ent,Float:{-16.0,-16.0,-36.0},Float:{16.0,16.0,36.0})
	set_pev(ent,pev_solid,SOLID_NOT)
	set_pev(ent,pev_movetype,MOVETYPE_TOSS)
	engfunc(EngFunc_SetOrigin,ent,at)

	new Float:ang[3]
	ang[1] = yaw
	set_pev(ent,pev_angles,ang)

	// thrown up and out by the blast, to a side picked by chance
	new Float:dir = random_float(0.0,360.0),Float:speed = random_float(140.0,240.0),Float:vel[3]
	vel[0] = floatcos(dir,degrees) * speed
	vel[1] = floatsin(dir,degrees) * speed
	vel[2] = random_float(260.0,340.0)
	set_pev(ent,pev_velocity,vel)

	// one of TS's deaths: the ragdoll starts from it (a name with "die" in it)
	new const deaths[][] = {"normal_die1","normal_die2","normal_die3","die_spin"}
	new seqs[4],n = 0
	for(new i = 0;i < sizeof deaths;i++)
	{
		new s = lookup_sequence(ent,deaths[i])
		if(s >= 0)
			seqs[n++] = s
	}
	set_pev(ent,pev_sequence,n ? seqs[random(n)] : 0)
	set_pev(ent,pev_frame,0.0)
	set_pev(ent,pev_framerate,1.0)
	set_pev(ent,pev_animtime,get_gametime())

	set_pev(ent,pev_fuser1,get_gametime() + life)
	set_task(life + 0.1,"H9Pilot_Gone",ent)
	return ent
}

// its time is up: gone, if it is still that body (an entity number is used again)
public H9Pilot_Gone(ent)
{
	if(!pev_valid(ent))
		return
	new cls[16]
	pev(ent,pev_classname,cls,charsmax(cls))
	new Float:until
	pev(ent,pev_fuser1,until)
	if(equal(cls,H9PILOT_CLASS) && until <= get_gametime())
		set_pev(ent,pev_flags,pev(ent,pev_flags) | FL_KILLME)
}
